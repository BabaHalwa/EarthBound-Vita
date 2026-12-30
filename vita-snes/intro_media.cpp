// SPDX-License-Identifier: GPL-2.0-only
#include "menu_media.h"
#include "data_dir.h"
#include "audio_stream.h"
#include <psp2/audioout.h>
#include <psp2/avplayer.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/sysmodule.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <vector>

namespace media {
namespace {
using gpsp_audio::Block;
using gpsp_audio::Frame;
constexpr char intro_pending_path[]=EB_DATA_DIR "/intro.pending";
constexpr auto skip_buttons=SCE_CTRL_CROSS|SCE_CTRL_START;

bool intro_skip_pressed() {
    SceCtrlData pad{};
    return sceCtrlPeekBufferPositive(0,&pad,1)>0 && (pad.buttons&skip_buttons);
}

void intro_status(const char* stage,int result) {
    std::fprintf(stderr,"[intro] %s: %08x\n",stage,unsigned(result));
    std::fflush(stderr);
    if(auto* log=std::fopen(EB_DATA_DIR "/earthbound.log","ab")){
        std::fprintf(log,"[intro] %s: %08x\n",stage,unsigned(result));std::fclose(log);
    }
}

bool valid_decoder(SceAvPlayerHandle handle) {
    const auto bits=static_cast<std::uint32_t>(handle);
    constexpr auto error_family=static_cast<std::uint32_t>(SCE_AVPLAYER_ERROR_INVALID_PARAM)&0xffff0000u;
    if (!bits || bits==UINT32_MAX || (bits&0xffff0000u)==error_family) return false;
    if (handle>0) return true;
    // Firmware can return a context pointer in the signed handle slot.
    const auto* context=reinterpret_cast<const void*>(static_cast<std::uintptr_t>(bits));
    return sceKernelFindMemBlockByAddr(context,0)>=0;
}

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
        thread=sceKernelCreateThread("m3-media-audio",run,0x10000100,0x10000,0,0,nullptr);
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

Output intro_output;
SceAvPlayerHandle decoder=0;
SceAvPlayerFrameInfo audio_frame{};
unsigned cursor=0, available=0;
Block intro_pending;
unsigned intro_pending_frames=0;
bool intro_first_audio=false;
std::atomic<bool> intro_audio_error{false}, intro_tail_done{false};

bool intro_samples(Block& block) {
    if (intro_audio_error.load(std::memory_order_relaxed)) return false;
    while (intro_pending_frames<block.size()) {
        if (!available) {
            if (!sceAvPlayerGetAudioData(decoder,&audio_frame)) {
                if (sceAvPlayerIsActive(decoder)) return false;
                if (!intro_pending_frames) {
                    intro_tail_done.store(true,std::memory_order_release);
                    return false;
                }
                std::fill(intro_pending.begin()+intro_pending_frames,intro_pending.end(),Frame{});
                break;
            }
            intro_tail_done.store(false,std::memory_order_release);
            const auto& format=audio_frame.details.audio;
            if (!audio_frame.pData || format.sampleRate!=gpsp_audio::output_rate ||
                format.channelCount!=2 || !format.size || format.size%sizeof(Frame)) {
                intro_audio_error.store(true,std::memory_order_relaxed);
                return false;
            }
            if (!intro_first_audio) {
                std::fprintf(stderr,"[intro] first audio frame: hz=%u channels=%u bytes=%u pts_ms=%llu\n",
                    unsigned(format.sampleRate),unsigned(format.channelCount),unsigned(format.size),
                    static_cast<unsigned long long>(audio_frame.timeStamp));
                std::fflush(stderr);
                intro_first_audio=true;
            }
            cursor=0;
            available=format.size/sizeof(Frame);
        }
        const unsigned count=std::min(available,gpsp_audio::block_frames-intro_pending_frames);
        std::memcpy(intro_pending.data()+intro_pending_frames,audio_frame.pData+cursor*sizeof(Frame),count*sizeof(Frame));
        intro_pending_frames+=count;
        available-=count;
        cursor+=count;
    }
    block=intro_pending;
    intro_pending_frames=0;
    return true;
}

void* decoder_alloc(void*,uint32_t align,uint32_t size) {
    if ((align & (align-1)) || !size) return nullptr;
    return memalign(std::max(align,uint32_t(sizeof(void*))),size);
}
void decoder_free(void*,void* ptr) { std::free(ptr); }

void* frame_alloc(void*,uint32_t alignment,uint32_t size) {
    constexpr auto page=256u*1024;
    if (!size || (alignment & (alignment-1))) return nullptr;
    alignment=std::max(alignment,page);
    if (size>UINT32_MAX-(alignment-1)) return nullptr;
    size=(size+alignment-1)&~(alignment-1);
    SceKernelAllocMemBlockOpt options{};
    options.size=sizeof options;
    options.attr=SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
    options.alignment=alignment;
    const auto id=sceKernelAllocMemBlock("m3-intro-frame",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,size,&options);
    if (id<0) return nullptr;
    void* data=nullptr;
    if (sceKernelGetMemBlockBase(id,&data)>=0 && data &&
        !(reinterpret_cast<std::uintptr_t>(data)&(alignment-1)) &&
        sceGxmMapMemory(data,size,SCE_GXM_MEMORY_ATTRIB_RW)>=0)
        return data;
    sceKernelFreeMemBlock(id);
    return nullptr;
}

void frame_free(void*,void* data) {
    if (!data) return;
    const auto id=sceKernelFindMemBlockByAddr(data,0);
    if (id>=0 && sceGxmUnmapMemory(data)>=0) sceKernelFreeMemBlock(id);
}

}
bool play_intro() {
    if (intro_skip_pressed()) return true;
    constexpr char path[]="app0:media/startup.mp4";
    auto* file=std::fopen(path,"rb");
    if (!file) return false;
    std::fclose(file);

    SceIoStat previous{};
    if (sceIoGetstat(intro_pending_path,&previous)>=0) {
        intro_status("previous playback interrupted, skipping this launch",sceIoRemove(intro_pending_path));
        return false;
    }
    const auto marker=sceIoOpen(intro_pending_path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
    if (marker<0) { intro_status("could not arm recovery marker, skipping",marker); return false; }
    const auto synced=sceIoSyncByFd(marker,0);
    const auto closed=sceIoClose(marker);
    if (synced<0 || closed<0) {
        intro_status("could not commit recovery marker, skipping",synced<0?synced:closed);
        sceIoRemove(intro_pending_path);
        return false;
    }
    intro_status("loading AVPlayer",0);
    const auto module=sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER);
    intro_status("sceSysmoduleLoadModule",module);
    if (module<0) { sceIoRemove(intro_pending_path); return false; }
    bool skipped=false, displayed=false;
    const char* result="initialization failed";
    SceAvPlayerInitData init{};
    init.memoryReplacement={nullptr,decoder_alloc,decoder_free,frame_alloc,frame_free};
    init.basePriority=0xa0;
    init.numOutputVideoFrameBuffers=5;
    init.autoStart=SCE_TRUE;
    intro_status("initializing decoder",0);
    decoder=sceAvPlayerInit(&init);
    intro_status("sceAvPlayerInit",decoder);
    if (valid_decoder(decoder)) {
        intro_status("decoder handle accepted",decoder);
        const auto source=sceAvPlayerAddSource(decoder,path);
        intro_status("sceAvPlayerAddSource",source);
        if (source>=0) {
            available=intro_pending_frames=0;
            intro_first_audio=false;
            intro_audio_error.store(false,std::memory_order_relaxed);
            intro_tail_done.store(false,std::memory_order_relaxed);
            if (intro_output.start(intro_samples)) {
                vita2d_texture frame_texture{};
                const auto start=sceKernelGetProcessTimeWide();
                auto last_frame=start;
                int previous_active=-1;
                result="decoder stalled";
                for (;;) {
                    if (intro_skip_pressed()) {
                        skipped=true;
                        result="skipped";
                        break;
                    }
                    if (!intro_output.active() || intro_audio_error.load(std::memory_order_relaxed)) {
                        result="audio failed";
                        break;
                    }
                    if (displayed) vita2d_wait_rendering_done();
                    SceAvPlayerFrameInfo frame{};
                    const auto now=sceKernelGetProcessTimeWide();
                    if (now-start>20000000) break;
                    const int active=sceAvPlayerIsActive(decoder)!=0;
                    if (active!=previous_active) {
                        intro_status(active?"playback active":"playback inactive",active);
                        previous_active=active;
                    }
                    if (sceAvPlayerGetVideoData(decoder,&frame)) {
                        const auto& video=frame.details.video;
                        if (!frame.pData || video.width!=960 || video.height!=544 ||
                            sceGxmTextureInitLinear(&frame_texture.gxm_tex,frame.pData,
                                SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC1,video.width,video.height,0)<0) {
                            result="unexpected video format";
                            break;
                        }
                        vita2d_start_drawing();
                        vita2d_clear_screen();
                        vita2d_draw_texture(&frame_texture,0,0);
                        vita2d_end_drawing();
                        vita2d_swap_buffers();
                        if (!displayed) {
                            std::fprintf(stderr,"[intro] first video frame: %ux%u pts_ms=%llu\n",
                                unsigned(video.width),unsigned(video.height),
                                static_cast<unsigned long long>(frame.timeStamp));
                            std::fflush(stderr);
                        }
                        displayed=true;
                        last_frame=now;
                    } else {
                        if (displayed && !active) {
                            const auto tail_end=now+50000;
                            while (intro_output.active() && !intro_tail_done.load(std::memory_order_acquire) &&
                                   sceKernelGetProcessTimeWide()<tail_end) sceKernelDelayThreadCB(1000);
                            result="completed";
                            break;
                        }
                        if (now-last_frame>(displayed?2500000:4000000)) break;
                        sceKernelDelayThreadCB(1000);
                    }
                }
                if (displayed) vita2d_wait_rendering_done();
            } else result="audio initialization failed";
            intro_output.stop();
            intro_status("sceAvPlayerStop",sceAvPlayerStop(decoder));
        } else result="source rejected";
        intro_status("sceAvPlayerClose",sceAvPlayerClose(decoder));
    }
    decoder=0;
    // Even a failed Init can leave the Controller runnable. Leave its code
    // mapped until process teardown. Successful sessions still close above.
    intro_status(result,0);
    sceIoRemove(intro_pending_path);
    return skipped;
}

}
