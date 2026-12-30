// SPDX-License-Identifier: GPL-2.0-only
// Adapted menu audio worker from gpsp-native/media.cpp; no startup video.
#include "menu_media.h"
#include "data_dir.h"
#include "audio_stream.h"
#include <psp2/audioout.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <cstdio>
#include <vector>
namespace media { namespace {
using gpsp_audio::Block;
using gpsp_audio::Frame;
class Output {
public:
    using Fill = bool (*)(Block&);
    bool start(Fill fill) {
        if (port>=0) return false;
        port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM,gpsp_audio::block_frames,
                                gpsp_audio::output_rate,SCE_AUDIO_OUT_MODE_STEREO);
        if (port<0) { report("open",port); return false; }
        const int length=sceAudioOutGetConfig(port,SCE_AUDIO_OUT_CONFIG_TYPE_LEN);
        const int frequency=sceAudioOutGetConfig(port,SCE_AUDIO_OUT_CONFIG_TYPE_FREQ);
        const int mode=sceAudioOutGetConfig(port,SCE_AUDIO_OUT_CONFIG_TYPE_MODE);
        int gain[2]{SCE_AUDIO_VOLUME_0DB,SCE_AUDIO_VOLUME_0DB};
        const auto channels=static_cast<SceAudioOutChannelFlag>(SCE_AUDIO_VOLUME_FLAG_L_CH|SCE_AUDIO_VOLUME_FLAG_R_CH);
        const int volume=sceAudioOutSetVolume(port,channels,gain);
        if (length!=int(gpsp_audio::block_frames) || frequency!=int(gpsp_audio::output_rate) ||
            mode!=SCE_AUDIO_OUT_MODE_STEREO || volume<0) {
            std::fprintf(stderr,"media_audio_config frames=%d hz=%d mode=%d volume=%08x\n",
                         length,frequency,mode,unsigned(volume));
            stop();
            return false;
        }
        fill_=fill;
        thread=sceKernelCreateThread("eb-menu-audio",run,0x10000100,0x10000,0,0,nullptr);
        int rc=thread;
        if (thread>=0) {
            Output* self=this;
            running.store(true,std::memory_order_release);
            rc=sceKernelStartThread(thread,sizeof self,&self);
            if (rc>=0) return true;
            sceKernelDeleteThread(thread);
            thread=-1;
        }
        report("thread",rc);
        stop();
        return false;
    }
    void stop() {
        running.store(false,std::memory_order_release);
        if (thread>=0) {
            sceKernelWaitThreadEnd(thread,nullptr,nullptr);
            sceKernelDeleteThread(thread);
            thread=-1;
        }
        if (port<0) return;
        const int drained=buffers.drain([&](const Frame* data) { return sceAudioOutOutput(port,data); });
        if (drained<0) { report("drain",drained); return; }
        const int released=sceAudioOutReleasePort(port);
        if (released<0) report("release",released);
        else port=-1;
    }
    bool active() const { return running.load(std::memory_order_acquire); }
private:
    static void report(const char* operation,int rc) {
        std::fprintf(stderr,"media_audio_%s=%08x\n",operation,unsigned(rc));
    }
    static int run(SceSize,void* arg) {
        auto& out=**static_cast<Output**>(arg);
        Block samples;
        while (out.active()) {
            if (!out.fill_(samples)) {
                sceKernelDelayThread(1000);
                continue;
            }
            if (!out.active()) break;
            const int rc=out.buffers.submit([&](Block& dest) { dest=samples; },
                                             [&](const Frame* data) { return sceAudioOutOutput(out.port,data); });
            if (rc<0) { report("output",rc); break; }
        }
        out.running.store(false,std::memory_order_release);
        return 0;
    }
    gpsp_audio::DeviceBuffers buffers;
    std::atomic<bool> running{false};
    Fill fill_=nullptr;
    int port=-1, thread=-1;
};

Output menu_output;
constexpr char theme_path[]="app0:media/menutheme.pcm";
constexpr const char* effect_paths[]{"app0:media/yes.pcm","app0:media/no.pcm","app0:media/pause.pcm","app0:media/confirm.pcm"};
std::FILE* theme=nullptr;
std::array<std::vector<Frame>,4> effects;
bool loaded_effects=false;
unsigned effect=0, effect_cursor=0, effect_gain=0, pause_cursor=0;
int envelope=0, theme_gain=0;
std::atomic<unsigned> levels{0}, event_id{0};
std::uint64_t fade_until=0;
bool menu_open=false;

void load_effects() {
    for (unsigned i=0;i<effects.size();++i) {
        auto* file=std::fopen(effect_paths[i],"rb");
        if (!file) continue;
        if (std::fseek(file,0,SEEK_END)==0) {
            const long size=std::ftell(file);
            if (size>0 && size<=4*1024*1024 && size%sizeof(Frame)==0) {
                auto& samples=effects[i];
                samples.resize(size/sizeof(Frame));
                std::rewind(file);
                if (std::fread(samples.data(),sizeof(Frame),samples.size(),file)!=samples.size())
                    samples.clear();
            }
        }
        std::fclose(file);
    }
    pause_cursor=effects[2].size();
    effect_cursor=effects[0].size();
    loaded_effects=true;
}

void read_theme(Block& block) {
    block.fill({});
    if (!theme) return;
    unsigned written=0;
    bool rewound=false;
    while (written<block.size()) {
        const auto count=std::fread(block.data()+written,sizeof(Frame),block.size()-written,theme);
        written+=count;
        if (written==block.size()) return;
        if (std::ferror(theme) || (!count && rewound) || std::fseek(theme,0,SEEK_SET)!=0) {
            std::fclose(theme);
            theme=nullptr;
            return;
        }
        rewound=true;
    }
}

bool menu_samples(Block& block) {
    if (!loaded_effects) load_effects();
    const auto mix=levels.load(std::memory_order_acquire);
    const auto request=event_id.exchange(0,std::memory_order_acq_rel);
    const auto event=static_cast<quick::Sound>(request&255);
    const unsigned fx=(mix>>8)&255;
    if (event==quick::Sound::pause && fx) { pause_cursor=0;effect_cursor=effects[effect].size(); }
    else if (event!=quick::Sound::none && fx) {
        effect=event==quick::Sound::confirm?((request&256)?3:0):event==quick::Sound::cancel?1:0;
        pause_cursor=effects[2].size();
        effect_cursor=0;
        effect_gain=event==quick::Sound::navigate?60:100;
    }
    const int goal=(mix&255)*48;
    const bool open=mix&(1u<<16);
    if (open || envelope) read_theme(block);
    else block.fill({});
    const auto& samples=effects[effect];
    for (auto& frame:block) {
        envelope=std::clamp(envelope+(open?4:-5),0,48000);
        theme_gain+=std::clamp(goal-theme_gain,-12,12);
        const int music=theme_gain*envelope/48000;
        const Frame sfx=fx && effect_cursor<samples.size()?samples[effect_cursor++]:Frame{};
        const Frame pause=fx && pause_cursor<effects[2].size()?effects[2][pause_cursor++]:Frame{};
        for (unsigned channel=0;channel<frame.size();++channel)
            frame[channel]=std::clamp(frame[channel]*music/4800+sfx[channel]*int(fx*effect_gain)/10000+
                                      pause[channel]*int(fx)/100,-32768,32767);
    }
    if (!fx) {
        effect_cursor=samples.size();
        pause_cursor=effects[2].size();
    }
    return true;
}
}

bool start_menu_audio() {
    if (!theme) {
        theme=std::fopen(theme_path,"rb");
        if (theme) std::setvbuf(theme,nullptr,_IOFBF,8192);
    }
    if (!theme) {
        bool has_effects=false;
        for (const char* path:effect_paths) {
            if (auto* file=std::fopen(path,"rb")) {
                std::fclose(file);
                has_effects=true;
                break;
            }
        }
        if (!has_effects) return false;
    }
    return menu_output.start(menu_samples);
}
bool menu_active() { return menu_output.active(); }

void update_menu_audio(const quick::Settings& settings,bool open,quick::Sound event) {
    const unsigned music=settings.menu_music?settings.music_volume:0;
    const unsigned fx=settings.menu_effects?settings.effects_volume:0;
    levels.store((unsigned(open)<<16)|(fx<<8)|music,std::memory_order_release);
    // Bundle the choice with the event so the worker cannot preview an old selection.
    if (event!=quick::Sound::none) event_id.store(unsigned(event)|(unsigned(settings.confirmation_sound)<<8),std::memory_order_release);
    if (menu_open && !open)
        fade_until=sceKernelGetProcessTimeWide()+200000;
    menu_open=open;
}

bool menu_fading() {
    return menu_output.active() && !menu_open && sceKernelGetProcessTimeWide()<fade_until;
}

void suspend_menu_audio() { menu_output.stop(); }

void stop_menu_audio() {
    menu_output.stop();
    if (theme) std::fclose(theme);
    theme=nullptr;
    menu_open=false;
    fade_until=0;
    theme_gain=envelope=0;
    effect_gain=0;
    pause_cursor=effects[2].size();
    event_id.store(0,std::memory_order_relaxed);
    levels.store(0,std::memory_order_relaxed);
}
}
