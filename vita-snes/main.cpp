// SPDX-License-Identifier: GPL-2.0-only
#include <libretro.h>
#include "audio_output.h"
#include "diagnostic_log.h"
#include "vita_log.h"
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <vita2d.h>
#include <cstdio>
#include <cerrno>
#include <cstring>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace {
#ifdef EARTHBOUND_PLUS
constexpr const char* dir = "ux0:data/earthbound-plus";
constexpr const char* rom = "ux0:data/earthbound-plus/earthbound.sfc";
constexpr const char* save = "ux0:data/earthbound-plus/earthbound.srm";
constexpr const char* temp = "ux0:data/earthbound-plus/earthbound.srm.tmp";
constexpr const char* backup_save = "ux0:data/earthbound-plus/earthbound.srm.bak";
#else
constexpr const char* dir = "ux0:data/earthbound";
constexpr const char* rom = "ux0:data/earthbound/earthbound.sfc";
constexpr const char* save = "ux0:data/earthbound/earthbound.srm";
constexpr const char* temp = "ux0:data/earthbound/earthbound.srm.tmp";
constexpr const char* backup_save = "ux0:data/earthbound/earthbound.srm.bak";
#endif
gpsp_audio::AudioOutput audio;
VitaLog log_writer;
uint64_t batch_calls = 0, batch_frames = 0, single_frames = 0, game_frames = 0;
uint64_t slow_frames = 0, longest_frame_us = 0;
size_t min_batch = SIZE_MAX, max_batch = 0;
vita2d_texture* texture = nullptr;
unsigned tex_w = 0, tex_h = 0;
SceCtrlData pad{};
bool rendered = false;

bool environment(unsigned cmd, void* data) {
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return *static_cast<retro_pixel_format*>(data) == RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *static_cast<const char**>(data) = dir; return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *static_cast<bool*>(data) = false; return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: return false;
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS: return true;
    default: return false;
    }
}
void video(const void* pixels, unsigned width, unsigned height, size_t pitch) {
    if (!pixels || !width || !height || width > 512 || height > 512 || pitch < width * 2) return;
    if (rendered) vita2d_wait_rendering_done();
    if (!texture || tex_w != width || tex_h != height) {
        if (texture) vita2d_free_texture(texture);
        texture = vita2d_create_empty_texture_format(width, height, SCE_GXM_TEXTURE_FORMAT_R5G6B5);
        tex_w = width; tex_h = height;
        if (!texture) return;
        vita2d_texture_set_filters(texture, SCE_GXM_TEXTURE_FILTER_POINT, SCE_GXM_TEXTURE_FILTER_POINT);
    }
    auto* dst = static_cast<uint8_t*>(vita2d_texture_get_datap(texture));
    const unsigned stride = vita2d_texture_get_stride(texture);
    for (unsigned y = 0; y < height; ++y)
        std::memcpy(dst + y * stride, static_cast<const uint8_t*>(pixels) + y * pitch, width * 2);
    vita2d_start_drawing();
    vita2d_clear_screen();
    // Fit the SNES 4:3 display into the 960x544 Vita screen.
    constexpr float h = 544.f, w = h * 4.f / 3.f;
    vita2d_draw_texture_scale(texture, (960.f-w)/2.f, 0, w/width, h/height);
    vita2d_end_drawing();
    vita2d_swap_buffers();
    rendered = true;
}
void sample(int16_t l, int16_t r) { ++single_frames; int16_t s[] = {l,r}; audio.push(s, 1); }
size_t batch(const int16_t* samples, size_t frames) { ++batch_calls; batch_frames += frames; min_batch = std::min(min_batch, frames); max_batch = std::max(max_batch, frames); audio.push(samples, frames); return frames; }
void poll() { sceCtrlPeekBufferPositive(0, &pad, 1); }
int16_t input(unsigned port, unsigned device, unsigned, unsigned id) {
    if (port || device != RETRO_DEVICE_JOYPAD) return 0;
    static const unsigned buttons[] = {SCE_CTRL_CROSS, SCE_CTRL_SQUARE, SCE_CTRL_SELECT,
        SCE_CTRL_START, SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT,
        SCE_CTRL_CIRCLE, SCE_CTRL_TRIANGLE, SCE_CTRL_LTRIGGER, SCE_CTRL_RTRIGGER};
    return id < sizeof(buttons)/sizeof(buttons[0]) && (pad.buttons & buttons[id]) ? 1 : 0;
}
bool load_save() {
    auto* p = static_cast<uint8_t*>(retro_get_memory_data(RETRO_MEMORY_SAVE_RAM));
    const size_t n = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!p || !n) return true;
    std::FILE* f = std::fopen(save, "rb");
    if (!f) return errno == ENOENT;
    std::vector<uint8_t> data(n);
    const size_t got = std::fread(data.data(), 1, n, f);
    const int extra = std::fgetc(f);
    const bool ok = got == n && extra == EOF && !std::ferror(f);
    std::fclose(f);
    if (ok) std::memcpy(p, data.data(), n);
    return ok;
}
bool write_save() {
    const auto* p = static_cast<const uint8_t*>(retro_get_memory_data(RETRO_MEMORY_SAVE_RAM));
    const size_t n = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!p || !n) return true;
    std::FILE* f = std::fopen(temp, "wb");
    if (!f) return false;
    bool ok = std::fwrite(p, 1, n, f) == n && std::fflush(f) == 0;
    if (std::fclose(f)) ok = false;
    if (!ok) { std::remove(temp); return false; }
    // Vita rename does not reliably replace an existing destination. Keep a backup.
    const char* backup = backup_save;
    std::remove(backup);
    const bool existed = std::rename(save, backup) == 0;
    if (std::rename(temp, save) != 0) {
        if (existed) std::rename(backup, save);
        return false;
    }
    return true;
}
void log_stats(const char* event, double fps, double rate, uint64_t elapsed) {
    char text[2048]; diagnostic::Buffer out(text, sizeof text);
    out.print("event=%s elapsed_us=%llu core_fps=%.6f core_rate=%.1f device_rate=%u format=s16_stereo frames=%llu batch_calls=%llu batch_frames=%llu batch_min=%u batch_max=%u single_frames=%llu slow_frames=%llu longest_frame_us=%llu log_failures=%u log_error=%08x log_skipped=%u\n",
        event, (unsigned long long)elapsed, fps, rate, gpsp_audio::output_rate,
        (unsigned long long)game_frames, (unsigned long long)batch_calls, (unsigned long long)batch_frames,
        unsigned(batch_calls ? min_batch : 0), unsigned(max_batch), (unsigned long long)single_frames, (unsigned long long)slow_frames, (unsigned long long)longest_frame_us,
        log_writer.failures(), unsigned(log_writer.error()), log_writer.skipped());
    audio.log(&out); out.finish();
    if (!std::strcmp(event, "clean_exit") || !std::strcmp(event, "loaded")) log_writer.critical(text); else log_writer.submit(text);
}
}
int main() {
    sceIoMkdir("ux0:data", 0777); sceIoMkdir(dir, 0777);
    log_writer.start();
#ifdef EARTHBOUND_PLUS
    log_writer.critical("\n--- EarthBound 2005 Plus test 00.01 startup ---\n");
#else
    log_writer.critical("\n--- EarthBound audio test 00.02 startup ---\n");
#endif
    if (vita2d_init() != 1) { log_writer.critical("video initialization failed\n"); log_writer.close(); return 1; }
    // Run at the core clock; presentation can repeat/drop a display refresh.
    vita2d_set_vblank_wait(0);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    retro_set_environment(environment); retro_set_video_refresh(video);
    retro_set_audio_sample(sample); retro_set_audio_sample_batch(batch);
    retro_set_input_poll(poll); retro_set_input_state(input);
    retro_init();
    retro_game_info game{}; game.path = rom;
    if (!retro_load_game(&game)) {
        log_writer.critical("ROM load failed; check isolated data directory\n");
        retro_deinit(); vita2d_fini(); log_writer.close(); return 1;
    }
    bool save_ok = load_save();
    if (!save_ok) log_writer.critical("SRAM size/read error; saving disabled\n");
    retro_system_av_info av{}; retro_get_system_av_info(&av);
    retro_system_info info{}; retro_get_system_info(&info);
    char details[512];
    std::snprintf(details, sizeof details, "core=%s version=%s fps=%.9f rate=%.3f base=%ux%u max=%ux%u sram=%u pixel=RGB565 audio=s16_stereo\n", info.library_name, info.library_version, av.timing.fps, av.timing.sample_rate, av.geometry.base_width, av.geometry.base_height, av.geometry.max_width, av.geometry.max_height, unsigned(retro_get_memory_size(RETRO_MEMORY_SAVE_RAM)));
    log_writer.critical(details);
    audio.open(unsigned(av.timing.sample_rate + 0.5));
    uint64_t deadline = sceKernelGetProcessTimeWide(), last_save = deadline, last_log = deadline;
    log_stats("loaded", av.timing.fps, av.timing.sample_rate, 0);
    const double frame_us = 1000000.0 / av.timing.fps;
    double next = double(deadline);
    for (;;) {
        const uint64_t begin = sceKernelGetProcessTimeWide();
        retro_run(); audio.end_frame(); ++game_frames;
        const uint64_t now = sceKernelGetProcessTimeWide();
        const uint64_t duration = now - begin;
        longest_frame_us = std::max(longest_frame_us, duration);
        if (duration > uint64_t(frame_us * 1.5)) ++slow_frames;
        if (now - last_log >= 5000000) {
            log_stats("periodic", av.timing.fps, av.timing.sample_rate, now-deadline);
            last_log = now;
        }
        if (save_ok && now - last_save >= 5000000) {
            if (!write_save()) log_writer.submit("SRAM write failed\n");
            last_save = now;
        }
        // SELECT + START exits cleanly; the system PS button can suspend the app.
        if ((pad.buttons & (SCE_CTRL_SELECT | SCE_CTRL_START)) == (SCE_CTRL_SELECT | SCE_CTRL_START)) break;
        next += frame_us;
        if (next > double(now)) sceKernelDelayThread(unsigned(next - double(now)));
        else if (double(now) - next > 250000) next = double(now);
    }
    if (save_ok && !write_save()) log_writer.submit("final SRAM write failed\n");
    audio.close(true);
    log_stats("clean_exit", av.timing.fps, av.timing.sample_rate, sceKernelGetProcessTimeWide()-deadline);
    log_writer.close(); retro_unload_game(); retro_deinit();
    if (rendered) vita2d_wait_rendering_done();
    if (texture) vita2d_free_texture(texture);
    vita2d_fini(); sceKernelExitProcess(0); return 0;
}
