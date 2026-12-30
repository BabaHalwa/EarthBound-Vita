// SPDX-License-Identifier: GPL-2.0-only
// EarthBound SNES frontend; menu font, palette, chord input and touch handling
// adapt the corresponding gpsp-native frontend.
#include <libretro.h>
#include "audio_output.h"
#include "diagnostic_log.h"
#include "vita_log.h"
#include "frontend_logic.h"
#include "state_container.h"
#include "atomic_storage.h"
#include "quick_menu.h"
#include "menu_settings_codec.h"
#include "localization.h"
#include "menu_media.h"
#include "touch_input.h"
extern "C" {
#include "third_party/sha256/sha256.h"
}
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/appmgr.h>
#include <vita2d.h>
#include <algorithm>
#include <atomic>
#include <array>
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <cstring>
#include <string>
#include <vector>
#include <utility>

static unsigned gxm_failures=0;
extern "C" void m3_gxm_allocation_failed(){++gxm_failures;}
#ifdef EARTHBOUND_WIDE_EXPERIMENT
extern "C" void eb_overdraw_begin(int enabled);
extern "C" const uint16_t* eb_overdraw_get();
extern "C" unsigned eb_overdraw_status();
extern "C" unsigned eb_overdraw_field_lines();
extern "C" unsigned eb_overdraw_replay_lines();
extern "C" unsigned eb_overdraw_mismatch_lines();
extern "C" unsigned eb_overdraw_waiting();
extern "C" unsigned eb_overdraw_overlay_lines();
extern "C" unsigned eb_overdraw_unsafe_overlay();
extern "C" unsigned eb_overdraw_masked_tiles();
extern "C" unsigned eb_overdraw_restored_objects();
extern "C" void eb_overdraw_profile(unsigned);
extern "C" const unsigned* eb_overdraw_timings();
extern "C" unsigned eb_overdraw_scene();
extern "C" unsigned eb_overdraw_passes();
extern "C" unsigned eb_overdraw_signals();
extern "C" void eb_overdraw_reset_scene();
#include "wide_slide.h"
#endif
#include "data_dir.h"
namespace {
constexpr char root[]=EB_DATA_DIR;
constexpr char rom_path[]=EB_DATA_DIR "/earthbound.sfc";
constexpr char sram_path[]=EB_DATA_DIR "/earthbound.srm";
constexpr char settings_path[]=EB_DATA_DIR "/frontend-settings.dat";
constexpr unsigned physical[12]={SCE_CTRL_CROSS,SCE_CTRL_SQUARE,SCE_CTRL_SELECT,SCE_CTRL_START,SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,SCE_CTRL_CIRCLE,SCE_CTRL_TRIANGLE,SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER};
constexpr const char* button_names[12]={"Cross","Square","Select","Start","Up","Down","Left","Right","Circle","Triangle","L","R"};
constexpr const char* snes_names[12]={"SNES B","SNES Y","SNES Select","SNES Start","SNES Up","SNES Down","SNES Left","SNES Right","SNES A","SNES X","SNES L","SNES R"};
constexpr unsigned deep=RGBA8(80,21,32,255), berry=RGBA8(121,28,48,255), cream=RGBA8(255,237,204,255), rose=RGBA8(234,190,176,255), gold=RGBA8(232,188,70,255);
eb::Settings settings;
eb::Chord chord;
quick::Menu qmenu;
gpsp_audio::AudioOutput audio;
VitaLog log_writer;
vita2d_texture* texture=nullptr;
unsigned width=0,height=0,guest_buttons=0;
SceCtrlData pad{};
std::array<uint8_t,32> rom_hash{};
std::vector<uint8_t> sram_snapshot;
bool sram_ok=false, rendered=false, present_frame=true, fast=false, exit_requested=false, legacy_settings_loaded=false;
bool suspended=false, power_changed=false;
unsigned previous=0;
#ifdef EARTHBOUND_WIDE_EXPERIMENT
vita2d_texture* wide_texture=nullptr;
bool wide_enabled=false, wide_visible=false, wide_guides=false;
eb::WideSlide wide_slide;
bool square_consumed=false;
uint64_t wide_counts[5]{}, wide_time=0, wide_peak=0, wide_frames=0;
struct FrameTiming {
    uint64_t native=0, scene=0, sprites=0, scenery=0, compose=0;
    uint64_t upload=0, wait=0, present=0, audio=0, maintenance=0;
    uint64_t run=0, peak=0, idle=0, input=0, audio_control=0, storage=0;
    unsigned frames=0, presented=0, extended=0, over_budget=0;
    unsigned fast_frames=0, field_frames=0, audio_inactive=0;
    uint64_t started=0;
    void report(diagnostic::Buffer& log, uint64_t now) {
        if (!frames) return;
        const double fps = now>started ? frames*1000000.0/(now-started) : 0;
        auto avg = [&](uint64_t total) { return unsigned(total / frames); };
        log.print("interval frames=%u fps=%.2f field=%u fast=%u presented=%u extended=%u over_budget=%u audio_inactive=%u\n",
            frames,fps,field_frames,fast_frames,presented,extended,over_budget,audio_inactive);
        log.print("mean_us run=%u peak_run=%u core=%u native_ppu=%u scene=%u sprites=%u scenery=%u compose=%u upload=%u gpu_wait=%u present=%u audio=%u maintenance=%u input=%u audio_control=%u storage=%u sleep=%u\n",
            avg(run),unsigned(peak),avg(run-std::min(run,native+scene+sprites+scenery+compose+upload+wait+present+audio)),
            avg(native),avg(scene),avg(sprites),avg(scenery),avg(compose),avg(upload),avg(wait),avg(present),avg(audio),avg(maintenance),avg(input),avg(audio_control),avg(storage),avg(idle));
        *this={};
    }
} timing;
bool profiling=false;
uint64_t clock_us() { return sceKernelGetProcessTimeWide(); }
uint64_t field_lines=0, replay_lines=0, mismatch_lines=0;
uint64_t waiting_frames=0, masked_tiles=0, recovered_objects=0;
uint64_t overlay_frames=0, overlay_fallbacks=0;
bool waiting_for_map=false, closing_overlay=false;
unsigned previous_reason=0;
bool wide_attempt=false, wide_upload_failed=false;
constexpr std::array<uint8_t,32> supported_rom{0xa8, 0xfe, 0x22, 0x26, 0x72, 0x80, 0x02, 0x78, 0x6d, 0x68, 0xc2, 0x7d, 0xdd, 0xdf, 0x0b, 0x90, 0xa8, 0x94, 0xdb, 0x52, 0xe4, 0xdf, 0xe2, 0x68, 0xfd, 0xf7, 0x2a, 0x68, 0xca, 0xe5, 0xf0, 0x2e};
#endif
uint64_t frame_count=0, slow_frames=0, longest=0, audio_callbacks=0, audio_frames=0;
float measured_fps=0;
double core_fps=0,core_rate=0;

struct VitaStorage {
    bool write(const std::string& path,const void* data,size_t size) {
        int fd=sceIoOpen(path.c_str(),SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666); if(fd<0)return false;
        auto* p=static_cast<const uint8_t*>(data); bool ok=true;
        while(size){int n=sceIoWrite(fd,p,size);if(n<=0){ok=false;break;}p+=n;size-=n;}
        if(ok)ok=sceIoSyncByFd(fd,0)>=0;
        if(sceIoClose(fd)<0)ok=false;
        return ok;
    }
    int status(const std::string& path) {
        SceIoStat st{};if(sceIoGetstat(path.c_str(),&st)>=0)return 1;
        errno=0; auto* f=std::fopen(path.c_str(),"rb");
        if(f){std::fclose(f);return 1;} return errno==ENOENT?0:-1;
    }
    void remove(const std::string& path){sceIoRemove(path.c_str());}
    bool rename(const std::string& from,const std::string& to){return sceIoRename(from.c_str(),to.c_str())>=0;}
};
bool atomic_file(const std::string& path,const void* data,size_t size) {
    VitaStorage storage;return eb::atomic_replace(path,data,size,storage);
}
bool exact_file(const std::string& path,void* data,size_t n) {
    auto* f=std::fopen(path.c_str(),"rb");if(!f)return false;
    bool ok=std::fread(data,1,n,f)==n && std::fgetc(f)==EOF && !std::ferror(f);
    if(std::fclose(f))ok=false;
    return ok;
}
bool hash_rom() {
    auto* f=std::fopen(rom_path,"rb");if(!f)return false;
    SHA256_CTX ctx;sha256_init(&ctx);uint8_t b[16384];size_t n;
    while((n=std::fread(b,1,sizeof b,f)))sha256_update(&ctx,b,n);
    bool ok=!std::ferror(f);std::fclose(f);if(ok)sha256_final(&ctx,rom_hash.data());return ok;
}
void load_settings() {
    eb::Settings candidate;
    if(exact_file(settings_path,&candidate,sizeof candidate)&&candidate.valid()){settings=candidate;legacy_settings_loaded=true;}
    else if(exact_file(std::string(settings_path)+".bak",&candidate,sizeof candidate)&&candidate.valid()){settings=candidate;legacy_settings_loaded=true;}
}
constexpr char menu_settings_path[]=EB_DATA_DIR "/menu-settings.dat";
bool read_menu_settings(const std::string& path,quick::Settings& result){
    auto* file=std::fopen(path.c_str(),"rb");if(!file)return false;
    eb::ConfigBytes buffer{};const size_t n=std::fread(buffer.data(),1,buffer.size(),file);
    const bool complete=std::fgetc(file)==EOF&&!std::ferror(file);std::fclose(file);
    return complete&&eb::decode_menu_settings(buffer.data(),n,result);
}
void sync_menu_settings(){
    static constexpr unsigned ids[]{0,8,3,2,4,5,6,7,10,11,1,9};
    for(unsigned i=0;i<12;++i){unsigned key=quick::physical[qmenu.settings.mapping[i]];for(unsigned j=0;j<12;++j)if(physical[j]==key){settings.mapping[ids[i]]=uint8_t(j);break;}}
    settings.display=qmenu.settings.snes_scale;settings.linear=qmenu.settings.linear;settings.volume=qmenu.settings.mute?0:qmenu.settings.volume;
    settings.analog=qmenu.settings.analog;settings.touch=qmenu.settings.touch_shortcuts;settings.fast_speed=qmenu.settings.fast_speed;settings.auto_resume=qmenu.settings.auto_resume?1:0;
    l10n::select(qmenu.settings.language,roms::Language::en);
    audio.set_volume(fast?settings.volume*qmenu.settings.fast_volume/100:settings.volume);
}
bool menu_media_ready(){
    static const char* paths[]={"app0:media/menutheme.pcm","app0:media/yes.pcm","app0:media/no.pcm","app0:media/pause.pcm","app0:media/confirm.pcm"};
    for(unsigned i=0;i<5;++i){auto* f=std::fopen(paths[i],"rb");if(!f)return false;bool ok=std::fseek(f,0,SEEK_END)==0;long n=ok?std::ftell(f):-1;std::fclose(f);if(n<=0||n%4||(i&&n>4*1024*1024))return false;}
    return true;
}
void load_menu_settings(){
    quick::Settings restored{};
    const bool loaded=read_menu_settings(menu_settings_path,restored)||read_menu_settings(std::string(menu_settings_path)+".bak",restored);
    if(loaded)qmenu.settings=restored;
    else if(legacy_settings_loaded) {
        // Import the 00.03 preferences without altering their original file.
        static constexpr unsigned ids[]{0,8,3,2,4,5,6,7,10,11,1,9};
        for(unsigned i=0;i<12;++i){unsigned key=physical[settings.mapping[ids[i]]];for(unsigned j=0;j<12;++j)if(quick::physical[j]==key){qmenu.settings.mapping[i]=uint8_t(j);break;}}
        qmenu.settings.snes_scale=settings.display;qmenu.settings.linear=settings.linear;qmenu.settings.volume=settings.volume;
        qmenu.settings.analog=settings.analog;qmenu.settings.touch_shortcuts=settings.touch;qmenu.settings.fast_speed=settings.fast_speed;qmenu.settings.auto_resume=settings.auto_resume?2:0;
    }
    sync_menu_settings();
}
void store_menu_settings(){auto bytes=eb::encode_menu_settings(qmenu.settings);if(!atomic_file(menu_settings_path,bytes.data(),bytes.size()))qmenu.notify("Settings could not be saved");else qmenu.dirty=false;}
bool load_sram() {
    auto* p=static_cast<uint8_t*>(retro_get_memory_data(RETRO_MEMORY_SAVE_RAM));size_t n=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if(!p||!n)return true;
    std::vector<uint8_t> data(n); errno=0; auto* f=std::fopen(sram_path,"rb");
    if(f){std::fclose(f);if(!exact_file(sram_path,data.data(),n))return false;}
    else if(errno==ENOENT){
        std::string backup=std::string(sram_path)+".bak"; errno=0; f=std::fopen(backup.c_str(),"rb");
        if(f){std::fclose(f);if(!exact_file(backup,data.data(),n))return false;}
        else if(errno==ENOENT){sram_snapshot.assign(p,p+n);return true;} else return false;
    }else return false;
    std::memcpy(p,data.data(),n);sram_snapshot=data;return true;
}
bool store_sram() {
    if(!sram_ok)return false;
    auto* p=static_cast<const uint8_t*>(retro_get_memory_data(RETRO_MEMORY_SAVE_RAM));size_t n=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if(!p||!n)return true;
    if(sram_snapshot.size()==n && !std::memcmp(p,sram_snapshot.data(),n))return true;
    if(!atomic_file(sram_path,p,n))return false;
    sram_snapshot.assign(p,p+n);return true;
}
std::string state_path(unsigned index){char b[128];if(index==5)std::snprintf(b,sizeof b,"%s/states/auto.dat",root);else if(index==6)std::snprintf(b,sizeof b,"%s/states/quick.dat",root);else std::snprintf(b,sizeof b,"%s/states/slot%u.dat",root,index+1);return b;}
bool encode_state(std::vector<uint8_t>& file) {
    const size_t n=retro_serialize_size();if(!n||n>2*1024*1024)return false;
    std::vector<uint8_t> data(n);if(!retro_serialize(data.data(),n))return false;
    eb::StateHeader h;h.size=unsigned(n);h.rom=rom_hash;h.checksum=eb::state_crc(h,data);
    file.resize(sizeof h+n);std::memcpy(file.data(),&h,sizeof h);std::memcpy(file.data()+sizeof h,data.data(),n);return true;
}
void store_timestamp(unsigned index){
    const auto now=std::time(nullptr);const uint64_t value=now>0?uint64_t(now):0;
    if(value>=946684800ull&&value<4102444800ull)atomic_file(state_path(index)+".time",&value,sizeof value);
}
uint64_t read_timestamp(const std::string& path){uint64_t v=0;return exact_file(path,&v,sizeof v)&&v>=946684800ull&&v<4102444800ull?v:0;}
bool state_save(unsigned index) {
    std::vector<uint8_t> file;if(!encode_state(file)||!atomic_file(state_path(index),file.data(),file.size()))return false;
    store_timestamp(index);return true;
}
bool read_state_file(const std::string& path,std::vector<uint8_t>& data,size_t expected) {
    auto* f=std::fopen(path.c_str(),"rb");if(!f)return false;
    eb::StateHeader h{};bool ok=std::fread(&h,sizeof h,1,f)==1 && h.size==data.size() && h.size<=2*1024*1024;
    if(ok)ok=std::fread(data.data(),1,data.size(),f)==data.size() && std::fgetc(f)==EOF && !std::ferror(f) && eb::state_valid(h,rom_hash,expected,data);
    std::fclose(f);return ok;
}
bool missing_file(const std::string& path) {
    errno=0;auto* f=std::fopen(path.c_str(),"rb");if(f){std::fclose(f);return false;}return errno==ENOENT;
}
bool safe_auto_replace(size_t n) {
    auto path=state_path(5); bool missing=missing_file(path); if(missing&&missing_file(path+".bak"))return true;
    if(!n||n>2*1024*1024)return false;
    std::vector<uint8_t> data(n);return missing?read_state_file(path+".bak",data,n):read_state_file(path,data,n);
}
bool state_load(unsigned index) {
    size_t n=retro_serialize_size();if(!n||n>2*1024*1024)return false;
    std::vector<uint8_t> data(n);auto path=state_path(index);
    if(!read_state_file(path,data,n)&&!read_state_file(path+".bak",data,n))return false;
    // A state must not roll back the current battery-backed save.
    auto* ram=static_cast<uint8_t*>(retro_get_memory_data(RETRO_MEMORY_SAVE_RAM));size_t sz=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    std::vector<uint8_t> battery;if(ram&&sz)battery.assign(ram,ram+sz);
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    eb_overdraw_begin(0);
    eb_overdraw_reset_scene();
    wide_slide={};
    wide_visible=false;
#endif
    bool ok=retro_unserialize(data.data(),data.size());
    if(ram&&sz==battery.size())std::memcpy(ram,battery.data(),sz);
    return ok;
}
using Thumbnail=std::array<uint16_t,60*40>;
bool capture_thumbnail(Thumbnail& pixels){
    if(!texture||!width||!height)return false;
    if(rendered)vita2d_wait_rendering_done();
    const auto* src=static_cast<const uint8_t*>(vita2d_texture_get_datap(texture));if(!src)return false;
    const auto stride=vita2d_texture_get_stride(texture);
    // Preserve the SNES 4:3 picture in the inherited 60x40 thumbnail card.
    for(unsigned y=0;y<40;++y)for(unsigned x=0;x<60;++x){
        uint16_t v=0;if(x>=3&&x<56)std::memcpy(&v,src+(y*height/40)*stride+((x-3)*width/53)*2,2);
        pixels[y*60+x]=v;
    }
    return true;
}
vita2d_texture* load_thumbnail(const std::string& path){
    Thumbnail pixels{};if(!exact_file(path,pixels.data(),sizeof pixels))return nullptr;
    auto* image=vita2d_create_empty_texture_format(60,40,SCE_GXM_TEXTURE_FORMAT_R5G6B5);if(!image)return nullptr;
    auto* dst=static_cast<uint8_t*>(vita2d_texture_get_datap(image));auto stride=vita2d_texture_get_stride(image);
    if(!dst){vita2d_free_texture(image);return nullptr;}
    for(unsigned y=0;y<40;++y)std::memcpy(dst+y*stride,pixels.data()+y*60,120);
    return image;
}
class AutoWorker {
    std::atomic<int> phase_{0}; // 0 idle, 1 queued, 2 writing, 3 success, 4 failure
    std::atomic<bool> stop_{false}, enabled_{false};
    std::vector<uint8_t> file_;Thumbnail preview_{};bool has_preview_=false;SceUID thread_=-1;int start_error_=0;
    struct GuardedStorage : VitaStorage {
        std::atomic<bool>& enabled;std::string primary;
        GuardedStorage(std::atomic<bool>& e,std::string p):enabled(e),primary(std::move(p)){}
        bool write(const std::string& p,const void* d,size_t n){return enabled.load(std::memory_order_acquire)&&VitaStorage::write(p,d,n);}
        bool rename(const std::string& from,const std::string& to){
            if((from==primary||from==primary+".tmp")&&!enabled.load(std::memory_order_acquire))return false;
            return VitaStorage::rename(from,to);
        }
    };
    static int run(unsigned,void* args){(*static_cast<AutoWorker**>(args))->work();return 0;}
    void work(){for(;;){if(phase_.load(std::memory_order_acquire)==1){phase_.store(2,std::memory_order_release);auto path=state_path(5);GuardedStorage fs(enabled_,path);bool ok=file_.size()>=sizeof(eb::StateHeader)&&safe_auto_replace(file_.size()-sizeof(eb::StateHeader))&&eb::atomic_replace(path,file_.data(),file_.size(),fs);
        if(ok&&enabled_.load(std::memory_order_acquire)){store_timestamp(5);if(has_preview_)atomic_file(path+".thumb",preview_.data(),sizeof preview_);}
        phase_.store(ok?3:4,std::memory_order_release);}
        else if(stop_.load(std::memory_order_acquire))break;else sceKernelDelayThread(10000);}}
public:
    bool start(){thread_=sceKernelCreateThread("eb-auto-save",run,0x10000100,0x10000,0,0,nullptr);if(thread_<0){start_error_=thread_;return false;}AutoWorker* self=this;int rc=sceKernelStartThread(thread_,sizeof self,&self);if(rc<0){start_error_=rc;sceKernelDeleteThread(thread_);thread_=-1;return false;}return true;}
    int start_error() const{return start_error_;}
    void enable(bool value){enabled_.store(value,std::memory_order_release);}
    bool submit(){if(thread_<0||phase_.load(std::memory_order_acquire)!=0||!enabled_.load(std::memory_order_acquire)||!encode_state(file_))return false;has_preview_=capture_thumbnail(preview_);phase_.store(1,std::memory_order_release);return true;}
    int poll(){const int p=phase_.load(std::memory_order_acquire);if(p==3||p==4){phase_.store(0,std::memory_order_release);return p==3?1:-1;}return 0;}
    void close(){if(thread_<0)return;stop_.store(true,std::memory_order_release);sceKernelWaitThreadEnd(thread_,nullptr,nullptr);sceKernelDeleteThread(thread_);thread_=-1;}
};
bool environment(unsigned cmd,void* data) {
    switch(cmd){case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:return *static_cast<retro_pixel_format*>(data)==RETRO_PIXEL_FORMAT_RGB565;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:*static_cast<const char**>(data)=root;return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*static_cast<bool*>(data)=false;return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES:case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:return true;
    default:return false;}
}
#ifdef EARTHBOUND_WIDE_EXPERIMENT
void apply_wide_setting(const char* control, bool notify=true){
    if(rom_hash!=supported_rom){
        qmenu.settings.widescreen=0;
        qmenu.notify("Wide view requires the tested USA ROM");
        return;
    }
    wide_slide.pause(sceKernelGetProcessTimeWide());
    wide_enabled=qmenu.settings.widescreen!=0;
    if(notify) qmenu.notify(wide_enabled ? "Widescreen On" : "Widescreen Off");
    char line[80];
    std::snprintf(line,sizeof line,"wide toggle=%s control=%s\n",wide_enabled?"on":"off",control);
    log_writer.critical(line);
}
void toggle_wide(const char* control){
    qmenu.settings.widescreen^=1;
    qmenu.dirty=true;
    apply_wide_setting(control);
}
#endif
void present(bool texture_ready=false){
    if(rendered && !texture_ready)vita2d_wait_rendering_done();
    vita2d_start_drawing();vita2d_clear_screen();
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    if(wide_visible && wide_texture && !qmenu.open && qmenu.position<=0){
        // Preserve the 7:6 pixel aspect ratio on the 960x544 panel.
        constexpr float h=960.f*224.f*6.f/(342.f*7.f);
        constexpr float top=(544.f-h)/2;
        vita2d_draw_texture_scale(wide_texture,0,top,960.f/342.f,h/224.f);
        const float mask=wide_slide.border()*960.f/342.f;
        if(mask>0){
            vita2d_draw_rectangle(0,top,mask,h,RGBA8(0,0,0,255));
            vita2d_draw_rectangle(960.f-mask,top,mask,h,RGBA8(0,0,0,255));
        }
        if(wide_guides){
            for(int edge : {43,299})
                vita2d_draw_rectangle(edge*960.f/342.f,top,2,h,RGBA8(255,0,255,255));
        }
    } else
#endif
    if(texture){
        const auto r=eb::display_rect(width,height,settings.display);
        const float blend=qmenu.integrated(),editor=qmenu.editor_blend();
        const float preview_h=300.f,preview_w=400.f;
        const float w=(r.w+(preview_w-r.w)*blend)*(1-editor)+600.f*editor;
        const float h=(r.h+(preview_h-r.h)*blend)*(1-editor)+340.f*editor;
        const float cx=(480.f-184.f*qmenu.slide())*(1-blend)+273.f*blend;
        const float x=(cx-w/2)*(1-editor)+24.f*editor;
        const float y=(272.f-h/2)*(1-editor)+96.f*editor;
        qmenu.draw_preview(false,x,y,w,h);
        vita2d_draw_texture_scale(texture,x,y,w/width,h/height);
        qmenu.draw_preview(true,x,y,w,h);
    }
    qmenu.draw();qmenu.draw_feedback();qmenu.draw_auto_save();qmenu.draw_fps(measured_fps);qmenu.draw_speed();
    vita2d_end_drawing();vita2d_swap_buffers();rendered=true;
}
void video(const void* pixels,unsigned w,unsigned h,size_t pitch) {
    if(!pixels||!present_frame||!w||!h||w>512||h>512||pitch<w*2)return;
    const uint64_t before_wait=profiling?clock_us():0;
    if(rendered)vita2d_wait_rendering_done();
    const uint64_t upload_start=profiling?clock_us():0;
    if(profiling)timing.wait+=upload_start-before_wait;
    if(!texture||w!=width||h!=height){if(texture)vita2d_free_texture(texture);texture=vita2d_create_empty_texture_format(w,h,SCE_GXM_TEXTURE_FORMAT_R5G6B5);width=w;height=h;if(!texture)return;}
    auto filter=settings.linear?SCE_GXM_TEXTURE_FILTER_LINEAR:SCE_GXM_TEXTURE_FILTER_POINT;
    vita2d_texture_set_filters(texture,filter,filter);
    auto* dst=static_cast<uint8_t*>(vita2d_texture_get_datap(texture));unsigned stride=vita2d_texture_get_stride(texture);
    for(unsigned y=0;y<h;++y)std::memcpy(dst+y*stride,static_cast<const uint8_t*>(pixels)+y*pitch,w*2);
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    wide_visible=false;
    waiting_for_map=wide_attempt && eb_overdraw_waiting();
    closing_overlay=wide_attempt && eb_overdraw_unsafe_overlay();
    bool native_scene=eb_overdraw_scene()!=0;
    bool got_edges=false;
    if(w==256 && h==224 && (wide_enabled || wide_slide.active())){
        if(!wide_texture){
            wide_texture=vita2d_create_empty_texture_format(342,224,SCE_GXM_TEXTURE_FORMAT_R5G6B5);
            if(wide_texture){auto* blank=vita2d_texture_get_datap(wide_texture);if(blank)std::memset(blank,0,vita2d_texture_get_stride(wide_texture)*224);}
        }
        if(wide_texture){
            auto* target=static_cast<uint8_t*>(vita2d_texture_get_datap(wide_texture));
            const unsigned row_bytes=vita2d_texture_get_stride(wide_texture);
            if(target && row_bytes>=684){
                vita2d_texture_set_filters(wide_texture,filter,filter);
                const auto* expanded=wide_attempt && !native_scene && !waiting_for_map && !closing_overlay ? eb_overdraw_get():nullptr;
                if(expanded){
                    for(unsigned y=0;y<224;++y)std::memcpy(target+y*row_bytes,expanded+y*360,684);
                    got_edges=true;
                }
                // Closing uses cached sides with live native pixels. It does
                // not require another extended render during battle/effects.
                for(unsigned y=0;y<224;++y) {
                    if(got_edges)std::memcpy(target+y*row_bytes,expanded+y*360,684);
                    else std::memcpy(target+y*row_bytes+86,dst+y*stride,512);
                }
                wide_visible=true;
            }
        }
        wide_upload_failed=!wide_visible;
        wide_slide.update(sceKernelGetProcessTimeWide(),wide_enabled && !native_scene && got_edges);
    }

#endif
    const uint64_t present_start=profiling?clock_us():0;
    if(profiling)timing.upload+=present_start-upload_start;
    present(true);
    if(profiling){
        timing.present+=clock_us()-present_start;
        ++timing.presented;
    }
}
size_t batch(const int16_t* p,size_t n){
    ++audio_callbacks;
    audio_frames+=n;
    if(!fast||qmenu.settings.fast_audio){
        const uint64_t started=profiling?clock_us():0;
        audio.push(p,n);
        if(profiling)timing.audio+=clock_us()-started;
    }
    return n;
}
void sample(int16_t l,int16_t r){
    int16_t p[]={l,r};
    batch(p,1);
}
void poll(){}
int16_t input(unsigned port,unsigned device,unsigned,unsigned id){return !port&&device==RETRO_DEVICE_JOYPAD&&id<12&&(guest_buttons&(1u<<id))?1:0;}
int power_event(int,int,int flags,void*) {
    if(flags&(SCE_POWER_CB_APP_SUSPEND|SCE_POWER_CB_SYSTEM_SUSPEND)){suspended=true;power_changed=true;}
    if(flags&(SCE_POWER_CB_APP_RESUME|SCE_POWER_CB_SYSTEM_RESUME)){suspended=false;power_changed=true;}
    return 0;
}
void message(const char* text){qmenu.notify(text);}
void show_error(bool sram_error) {
    for(;;){SceCtrlData p{};sceCtrlPeekBufferPositive(0,&p,1);vita2d_start_drawing();vita2d_clear_screen();
        qmenu.draw_startup_error(sram_error,0,0);vita2d_end_drawing();vita2d_swap_buffers();
        if(p.buttons&(SCE_CTRL_CIRCLE|SCE_CTRL_CROSS))break;
        sceKernelDelayThread(16667);}
}
void refresh_slots(){
    if(rendered)vita2d_wait_rendering_done();
    for(unsigned i=0;i<5;++i){auto path=state_path(i);auto& entry=qmenu.slots[i];
        if(entry.thumbnail){vita2d_free_texture(entry.thumbnail);entry.thumbnail=nullptr;}
        const bool primary=!missing_file(path);entry.occupied=primary||!missing_file(path+".bak");entry.time=read_timestamp(path+(primary?".time":".time.bak"));
        if(!entry.occupied)continue;
        entry.thumbnail=load_thumbnail(path+".thumb");
    }
}
void save_thumbnail(unsigned index){
    if(index>5)return;
    Thumbnail pixels{};if(capture_thumbnail(pixels))atomic_file(state_path(index)+".thumb",pixels.data(),sizeof pixels);
}
bool erase_state(unsigned index){
    auto path=state_path(index);bool ok=true;for(const auto& file:{path,path+".bak",path+".thumb",path+".thumb.bak",path+".time",path+".time.bak"})if(!missing_file(file)&&sceIoRemove(file.c_str())<0)ok=false;return ok;
}
void log_stats(const char* event,uint64_t elapsed){char text[3072];diagnostic::Buffer b(text,sizeof text);b.print("event=%s elapsed_us=%llu frames=%llu core_fps=%.6f rate=%.1f slow_frames=%llu longest_frame_us=%llu callbacks=%llu source_frames=%llu gxm_failures=%u sram_ok=%u log_failures=%u log_error=%08x\n",event,(unsigned long long)elapsed,(unsigned long long)frame_count,core_fps,core_rate,(unsigned long long)slow_frames,(unsigned long long)longest,(unsigned long long)audio_callbacks,(unsigned long long)audio_frames,gxm_failures,unsigned(sram_ok),log_writer.failures(),unsigned(log_writer.error()));audio.log(&b);
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    b.print("wide enabled=%u presented=%llu incomplete=%llu geometry=%llu unsafe_clip=%llu texture_error=%llu field_lines=%llu ppu_lines=%llu map_mismatch_lines=%llu avg_us=%llu peak_us=%llu measured_fps=%.2f border_px=%.2f\n",
        unsigned(wide_enabled),(unsigned long long)wide_counts[0],(unsigned long long)wide_counts[1],
        (unsigned long long)wide_counts[2],(unsigned long long)wide_counts[3],(unsigned long long)wide_counts[4],
        (unsigned long long)field_lines,(unsigned long long)replay_lines,(unsigned long long)mismatch_lines,
        (unsigned long long)(wide_time/std::max<uint64_t>(1,wide_frames)),(unsigned long long)wide_peak,
        measured_fps,wide_slide.border());
    b.print("presentation scene=%u signals=%x extended_calls=%u pref=%u border_px=%.2f\n",eb_overdraw_scene(),eb_overdraw_signals(),eb_overdraw_passes(),unsigned(wide_enabled),wide_slide.border());
    b.print("wide map_wait=%llu masked_tiles=%llu recovered_obj_tiles=%llu\n",
        (unsigned long long)waiting_frames,(unsigned long long)masked_tiles,
        (unsigned long long)recovered_objects);
    b.print("wide overlay_frames=%llu overlay_fallbacks=%llu\n",
        (unsigned long long)overlay_frames,(unsigned long long)overlay_fallbacks);
#endif
    timing.report(b,clock_us());
    b.finish();if(!std::strcmp(event,"exit"))log_writer.critical(text);else log_writer.submit(text);}
}
int main(){
    sceIoMkdir("ux0:data",0777);sceIoMkdir(root,0777);
    log_writer.start();
    log_writer.critical("\n--- EarthBound Vita v1.1.0 | L+R+Square widescreen | Start+Select menu ---\n");
    if(vita2d_init_advanced(1024*1024)!=1){log_writer.critical("video init failed\n");log_writer.close();return 1;}
    vita2d_set_vblank_wait(0);sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    if(!qmenu.init()){log_writer.critical("quick menu assets unavailable\n");vita2d_fini();log_writer.close();return 1;}
    sceIoMkdir(EB_DATA_DIR "/states",0777);
    front::start_touch();quick::menu_media_available=menu_media_ready();load_settings();load_menu_settings();
    if(!hash_rom()){log_writer.critical("ROM missing or unreadable\n");show_error(false);front::stop_touch();qmenu.shutdown();vita2d_fini();log_writer.close();return 1;}
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    if(qmenu.settings.widescreen)apply_wide_setting("startup",false);
#endif
    if(qmenu.settings.startup_intro){log_writer.critical("intro begin\n");media::play_intro();log_writer.critical("intro end\n");}
    while(true){SceCtrlData skip{};sceCtrlPeekBufferPositive(0,&skip,1);if(!skip.buttons)break;sceKernelDelayThreadCB(10000);}
    retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(sample);retro_set_audio_sample_batch(batch);retro_set_input_poll(poll);retro_set_input_state(input);
    retro_init();retro_game_info game{};game.path=rom_path;
    if(!retro_load_game(&game)){log_writer.critical("ROM rejected by core\n");show_error(false);retro_deinit();front::stop_touch();qmenu.shutdown();vita2d_fini();log_writer.close();return 1;}
    sram_ok=load_sram();if(!sram_ok){log_writer.critical("SRAM read failed; refusing to overwrite\n");show_error(true);retro_unload_game();retro_deinit();front::stop_touch();qmenu.shutdown();vita2d_fini();log_writer.close();return 1;}
    retro_system_av_info av{};retro_get_system_av_info(&av);core_fps=av.timing.fps;core_rate=av.timing.sample_rate;
    if(core_fps<40||core_fps>70||core_rate<8000||core_rate>192000){log_writer.critical("unsupported core timing\n");retro_unload_game();retro_deinit();front::stop_touch();qmenu.shutdown();vita2d_fini();log_writer.close();return 1;}
    const int callback=sceKernelCreateCallback("EarthBound power",0,power_event,nullptr);
    const int power_slot=callback<0?callback:scePowerRegisterCallback(callback);
    if(power_slot<0)log_writer.critical("power callback registration failed\n");
    AutoWorker auto_worker;quick::auto_worker_available=auto_worker.start();auto_worker.enable(qmenu.settings.auto_resume!=0);
    if(!quick::auto_worker_available){char error[100];std::snprintf(error,sizeof error,"automatic checkpoint worker unavailable error=%08x\n",unsigned(auto_worker.start_error()));log_writer.critical(error);}
    if(settings.auto_resume&&sram_ok){
        const size_t n=retro_serialize_size();std::vector<uint8_t> checkpoint(n&&n<=2*1024*1024?n:0);auto path=state_path(5);
        const bool primary=n && n<=2*1024*1024 && read_state_file(path,checkpoint,n);
        const bool backup=!primary && n && n<=2*1024*1024 && read_state_file(path+".bak",checkpoint,n);
        const bool valid=primary||backup;
        bool resume=valid&&qmenu.settings.auto_resume==2;
        if(valid&&qmenu.settings.auto_resume==1){
            qmenu.resume_slot.thumbnail=load_thumbnail(path+(primary?".thumb":".thumb.bak"));qmenu.resume_slot.time=read_timestamp(path+(primary?".time":".time.bak"));qmenu.show_resume();
            if(quick::menu_media_available&&!media::start_menu_audio()){media::stop_menu_audio();quick::menu_media_available=false;log_writer.submit("menu audio port unavailable\n");}
            bool gate_resume=true;unsigned old=0;quick::Action choice=quick::Action::none;
            while(choice==quick::Action::none){
                sceKernelCheckCallback();if(suspended){sceKernelDelayThreadCB(10000);continue;}
                const auto now=sceKernelGetProcessTimeWide();qmenu.animate(now);SceCtrlData pad_resume{};sceCtrlPeekBufferPositive(0,&pad_resume,1);
                unsigned pressed=pad_resume.buttons&~old;old=pad_resume.buttons;auto touch=front::poll_touch(now);
                if(gate_resume){if(!pad_resume.buttons&&!touch.contacts)gate_resume=false;pressed=0;}
                if(!gate_resume){choice=qmenu.input(pressed);if(choice==quick::Action::none&&!pressed)choice=qmenu.touch(touch);}
                if(quick::menu_media_available)media::update_menu_audio(qmenu.settings,true,qmenu.take_sound());
                present();sceKernelDelayThreadCB(16667);
            }
            while(qmenu.showing_resume()){qmenu.animate(sceKernelGetProcessTimeWide());present();sceKernelDelayThreadCB(16667);}
            if(quick::menu_media_available)media::stop_menu_audio();
            if(rendered)vita2d_wait_rendering_done();
            if(qmenu.resume_slot.thumbnail){vita2d_free_texture(qmenu.resume_slot.thumbnail);qmenu.resume_slot.thumbnail=nullptr;}
            front::reset_touch();resume=choice==quick::Action::resume;
        }
        if(resume){if(state_load(5))message("Auto-resume loaded");else message("Auto-resume failed");}
        else if(!valid)message("No valid auto-resume checkpoint");
    }
    refresh_slots();audio.set_volume(settings.volume);if(!audio.open(unsigned(core_rate+.5)))message("Audio output unavailable; see log");
    bool menu_audio=false,gate=false;uint64_t start=sceKernelGetProcessTimeWide(),last_log=start,last_save=start,last_fps=start,base_frames=0;
    uint64_t fast_start=start,fast_frames=0,auto_elapsed=0,auto_last=0,auto_retry=0;
    unsigned auto_healthy=0,auto_interval=qmenu.settings.auto_interval;bool auto_enabled=qmenu.settings.auto_resume!=0;
    double deadline=double(start);unsigned fast_phase=0;
    const auto restart_audio=[&]{
        audio.close(true);
        audio.set_volume(fast?settings.volume*qmenu.settings.fast_volume/100:settings.volume);
        if(fast && !qmenu.settings.fast_audio)return;
        if(!audio.open(unsigned(core_rate+.5)))log_writer.submit("audio restart failed; see audio error counter\n");
        if(fast)audio.set_accelerated(settings.fast_speed);
    };
    uint64_t menu_started=0, suspend_started=0;
    const auto finish_interval=[&](const char* event){
        if(qmenu.settings.diagnostics && timing.frames)log_stats(event,clock_us()-start);
        timing={};
        profiling=false;
    };
    const auto open_menu=[&]{
        if(!menu_audio){
            finish_interval("menu_enter");
            menu_started=clock_us();
            audio.close(true);
            menu_audio=true;
            if(quick::menu_media_available && !media::start_menu_audio()){
                media::stop_menu_audio();
                quick::menu_media_available=false;
                log_writer.submit("menu audio port unavailable\n");
            }
        }
        fast=false;
        qmenu.speed_indicator(false);
        guest_buttons=0;
        gate=true;
        front::reset_touch();
        refresh_slots();
    };
    const auto toggle_fast=[&](uint64_t now){
        finish_interval(fast?"fast_end":"fast_begin");
        fast=!fast;fast_phase=0;fast_start=now;fast_frames=0;qmenu.speed_indicator(fast);restart_audio();
        last_fps=last_log=fast_start=clock_us();
        base_frames=frame_count;
        deadline=double(last_fps);
        log_writer.submit(fast?"mode=fast-forward\n":"mode=gameplay\n");
    };
    const auto apply_action=[&](quick::Action action){
        if(action==quick::Action::none)return;
#ifdef EARTHBOUND_WIDE_EXPERIMENT
        if(action==quick::Action::wide_toggle){apply_wide_setting("Display");return;}
#endif
        if(action==quick::Action::exit){exit_requested=true;return;}
        if(action==quick::Action::fast_toggle){fast=true;fast_phase=0;fast_start=sceKernelGetProcessTimeWide();fast_frames=0;qmenu.speed_indicator(true);return;}
        if(action==quick::Action::restart){
#ifdef EARTHBOUND_WIDE_EXPERIMENT
            eb_overdraw_begin(0);
            wide_slide={};
            eb_overdraw_reset_scene();
            wide_visible=false;
#endif
            retro_reset();qmenu.status="Game restarted";return;
        }
        const bool quick=action==quick::Action::quick_save||action==quick::Action::quick_load;
        const unsigned index=quick?6:qmenu.slot;bool ok=false;
        if(action==quick::Action::save||action==quick::Action::quick_save){ok=state_save(index);if(ok&&!quick)save_thumbnail(index);}
        else if(action==quick::Action::load||action==quick::Action::quick_load)ok=state_load(index);
        else if(action==quick::Action::erase)ok=erase_state(index);
        refresh_slots();
        if(quick&&!qmenu.open)qmenu.notify(ok?"Complete":"State operation failed");else qmenu.status=ok?"@complete":"State operation failed";
        if(ok&&action==quick::Action::load)qmenu.manual_load_completed();
    };
    const auto shortcut=[&](front::Shortcut action,uint64_t now){
        using A=front::Shortcut;
        switch(action){
        case A::menu:qmenu.open_page(quick::Page::home);open_menu();break;
        case A::fast_forward:toggle_fast(now);break;
        case A::fast_speed:qmenu.settings.fast_speed=2+(qmenu.settings.fast_speed-1)%4;qmenu.dirty=true;break;
        case A::integer_scale:qmenu.settings.snes_scale=qmenu.settings.snes_scale==1?0:1;qmenu.dirty=true;break;
        case A::scale:qmenu.settings.snes_scale=(qmenu.settings.snes_scale+1)%3;qmenu.dirty=true;break;
        case A::filter:qmenu.settings.linear^=1;qmenu.dirty=true;break;
        case A::analog:qmenu.settings.analog^=1;qmenu.dirty=true;break;
        case A::audio:qmenu.settings.mute^=1;qmenu.dirty=true;break;
        case A::save_menu:qmenu.open_page(quick::Page::save);open_menu();break;
        case A::load_menu:qmenu.open_page(quick::Page::load);open_menu();break;
        case A::quick_save:audio.close(true);apply_action(quick::Action::quick_save);fast=false;restart_audio();deadline=double(sceKernelGetProcessTimeWide());break;
        case A::quick_load:qmenu.confirm_quick_load();open_menu();break;
#ifdef EARTHBOUND_WIDE_EXPERIMENT
        case A::widescreen:toggle_wide("touch");break;
#endif
        case A::fps:qmenu.settings.fps^=1;qmenu.dirty=true;break;
        default:break;
        }
        if(qmenu.dirty){sync_menu_settings();auto_worker.enable(qmenu.settings.auto_resume!=0);store_menu_settings();}
    };
    while(!exit_requested){
        sceKernelCheckCallback();SceAppMgrSystemEvent ev{};
        if(sceAppMgrReceiveSystemEvent(&ev)>=0&&ev.systemEvent==SCE_APPMGR_SYSTEMEVENT_ON_RESUME){suspended=false;power_changed=true;}
        if(power_changed){
#ifdef EARTHBOUND_WIDE_EXPERIMENT
            wide_slide.pause(sceKernelGetProcessTimeWide());
#endif
            finish_interval(suspended?"suspend":"resume");
            if(suspended)suspend_started=clock_us();
            else {
                char line[112];
                std::snprintf(line,sizeof line,"mode=resume paused_us=%llu\n",
                    (unsigned long long)(suspend_started?clock_us()-suspend_started:0));
                log_writer.submit(line);
                suspend_started=0;
            }
            power_changed=false;fast=false;qmenu.speed_indicator(false);guest_buttons=0;chord.reset();front::reset_touch();gate=true;audio.close(true);
            auto_last=0;auto_healthy=0;
            if(suspended){if(menu_audio&&quick::menu_media_available)media::suspend_menu_audio();if(sram_ok&&!store_sram())log_writer.submit("suspend SRAM write failed\n");}
            else {if(menu_audio&&quick::menu_media_available){if(!media::start_menu_audio()){media::stop_menu_audio();quick::menu_media_available=false;qmenu.open_page(quick::Page::home);log_writer.submit("menu audio resume failed\n");}}else if(!menu_audio)restart_audio();deadline=double(sceKernelGetProcessTimeWide());fast_start=sceKernelGetProcessTimeWide();fast_frames=0;last_fps=fast_start;base_frames=frame_count;}}
        if(suspended){sceKernelDelayThreadCB(10000);continue;}
        const uint64_t now=sceKernelGetProcessTimeWide();qmenu.animate(now);
#ifdef EARTHBOUND_WIDE_EXPERIMENT
        if(qmenu.open||qmenu.position>0)wide_slide.pause(now);
#endif
        sceCtrlPeekBufferPositive(0,&pad,1);unsigned raw=pad.buttons,pressed=raw&~previous;previous=raw;
        auto touch=front::poll_touch(now);if(gate){if(!raw)gate=false;pressed=0;}
        // animate() can finish closing before this branch. Menu ownership
        // must still be released even if the last animated frame was skipped.
        if(menu_audio||qmenu.open||qmenu.position>0){
            auto_last=0;auto_healthy=0;
            if(!menu_audio)open_menu();
            bool menu_toggle=false;chord.update(raw,SCE_CTRL_START,SCE_CTRL_SELECT,menu_toggle);
            if(menu_toggle&&!gate){qmenu.toggle();gate=true;front::reset_touch();qmenu.cancel_touch();}
            if(qmenu.open && !gate){const bool capturing=qmenu.capture_buttons(raw);quick::Action act=capturing?quick::Action::none:qmenu.input(pressed);
                if(!pressed){auto t=qmenu.touch(touch);if(act==quick::Action::none)act=t;}else{front::reset_touch();qmenu.cancel_touch();}
                qmenu.scroll_input(raw,int(pad.ly)-128);apply_action(act);
                if(qmenu.dirty){sync_menu_settings();auto_worker.enable(qmenu.settings.auto_resume!=0);store_menu_settings();}}
            auto sound=qmenu.take_sound();if(quick::menu_media_available){
                if(!media::menu_active()){media::stop_menu_audio();quick::menu_media_available=false;qmenu.open_page(quick::Page::home);gate=true;log_writer.submit("menu audio output failed\n");}
                else media::update_menu_audio(qmenu.settings,qmenu.open,sound);
            }
            if(!qmenu.open&&qmenu.position<=0&&!exit_requested){
                if(quick::menu_media_available)media::stop_menu_audio();
                menu_audio=false;
                gate=true;
                chord.reset();
                front::reset_touch();
                restart_audio();
                last_log=last_fps=fast_start=clock_us();
                deadline=double(last_fps);
                fast_frames=0;
                base_frames=frame_count;
                char line[128];
                std::snprintf(line,sizeof line,"mode=%s menu_us=%llu audio_running=%u\n",
                    fast?"fast-forward":"gameplay",(unsigned long long)(last_fps-menu_started),unsigned(audio.healthy()));
                log_writer.critical(line);
            }
            else if(!exit_requested){present();sceKernelDelayThreadCB(16667);}
            continue;
        }
        if(auto_enabled!=(qmenu.settings.auto_resume!=0)||auto_interval!=qmenu.settings.auto_interval){auto_enabled=qmenu.settings.auto_resume!=0;auto_interval=qmenu.settings.auto_interval;auto_elapsed=0;auto_last=0;auto_healthy=0;}
        if(auto_enabled&&!fast){if(auto_last&&now>=auto_last)auto_elapsed+=now-auto_last;auto_last=now;}else auto_last=0;
        if(const int result=auto_worker.poll()){qmenu.auto_save_finished(result>0);if(result>0)auto_elapsed=0;else log_writer.submit("automatic checkpoint failed or cancelled\n");}
        bool toggle=false;unsigned filtered=gate?0:chord.update(raw,SCE_CTRL_START,SCE_CTRL_SELECT,toggle);
        if(toggle){qmenu.toggle();open_menu();continue;}
        bool consume_input=false;
        if(qmenu.settings.touch_shortcuts){
            auto trigger=front::gameplay_shortcut(touch,qmenu.settings.touch,now);
            if(trigger.action!=front::Shortcut::none){
                shortcut(trigger.action,now);
                if(qmenu.open)continue;
#ifdef EARTHBOUND_WIDE_EXPERIMENT
                consume_input=trigger.action==front::Shortcut::widescreen;
                if(consume_input)filtered=0;
#endif
            }
        }
#ifdef EARTHBOUND_WIDE_EXPERIMENT
        if(!(raw&(SCE_CTRL_SQUARE|SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER)))square_consumed=false;
        if(!consume_input && !gate && !square_consumed && (pressed&SCE_CTRL_SQUARE) &&
            (raw&(SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER))==(SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER)){
            square_consumed=true;
            toggle_wide("L+R+Square");
            store_menu_settings();
        }
        if(square_consumed)filtered&=~SCE_CTRL_SQUARE;
        if(!consume_input && !gate && !square_consumed && (pressed&SCE_CTRL_SQUARE) && pad.rx<40){
            wide_guides=!wide_guides;square_consumed=true;
            message(wide_guides?"Wide guides ON":"Wide guides OFF");
        }
        if(square_consumed){filtered=0;consume_input=true;} // Consume buttons and analog until full release.

#endif
        guest_buttons=eb::map_buttons(settings,filtered,physical);
        if(!consume_input && settings.analog){int dz=qmenu.settings.deadzone;if(128-int(pad.ly)>=dz)guest_buttons|=1u<<RETRO_DEVICE_ID_JOYPAD_UP;if(int(pad.ly)-128>dz)guest_buttons|=1u<<RETRO_DEVICE_ID_JOYPAD_DOWN;if(128-int(pad.lx)>=dz)guest_buttons|=1u<<RETRO_DEVICE_ID_JOYPAD_LEFT;if(int(pad.lx)-128>dz)guest_buttons|=1u<<RETRO_DEVICE_ID_JOYPAD_RIGHT;}
        profiling=qmenu.settings.diagnostics;
        eb_overdraw_profile(profiling);
        if(profiling && !timing.frames)timing.started=std::max(now,last_log);
        present_frame=!fast||(fast_phase++%settings.fast_speed)==0;
#ifdef EARTHBOUND_WIDE_EXPERIMENT
        wide_attempt=present_frame && wide_enabled && eb_overdraw_scene()==0;
        eb_overdraw_begin(wide_attempt ? 1 : wide_enabled ? 2 : 0);
        if(present_frame){wide_visible=false;wide_upload_failed=false;waiting_for_map=closing_overlay=false;}
#endif
        const uint64_t began=clock_us();
        if(profiling)timing.input+=began-std::max(now,timing.started);
        retro_run();
        const uint64_t run_end=clock_us();
        if(profiling){
            const unsigned* phases=eb_overdraw_timings();
            timing.native+=phases[0];
            timing.scene+=phases[1];
            timing.sprites+=phases[2];
            timing.scenery+=phases[3];
            timing.compose+=phases[4];
            timing.run+=run_end-began;
            timing.peak=std::max(timing.peak,run_end-began);
            ++timing.frames;
            timing.fast_frames+=fast;
            timing.field_frames+=eb_overdraw_scene()==0;
            timing.extended+=eb_overdraw_field_lines()!=0;
            timing.audio_inactive+=!audio.healthy() && (!fast||qmenu.settings.fast_audio);
            timing.over_budget+=run_end-began>1000000.0/(core_fps*(fast?settings.fast_speed:1));
        }
#ifdef EARTHBOUND_WIDE_EXPERIMENT
        static unsigned last_scene=99;
        const unsigned scene=eb_overdraw_scene();
        if(scene!=last_scene){
            const char* names[]={"field","startup-fixed","encounter-or-exit","battle-return","scripted-camera","fixed-layout"};
            char event[240];std::snprintf(event,sizeof event,"presentation frame=%llu scene=%s signals=%x wide_pref=%u border_px=%.2f extended_calls=%u\n",
                (unsigned long long)frame_count,names[std::min(scene,5u)],eb_overdraw_signals(),unsigned(wide_enabled),wide_slide.border(),eb_overdraw_passes());
            log_writer.submit(event);last_scene=scene;
        }
#endif
#ifdef EARTHBOUND_WIDE_EXPERIMENT
        if(wide_attempt){
            unsigned status=eb_overdraw_status();
            if(!status && wide_upload_failed)status=4;
            if(status && status!=previous_reason){
                const char* reasons[]{"","wide fallback: incomplete scanline coverage\n",
                    "wide fallback: unsupported resolution or interlace\n","wide fallback: window bounds\n","wide fallback: texture allocation\n"};
                log_writer.submit(reasons[status]);
            }
            previous_reason=status;
            if(status)++wide_counts[status];
            if(wide_visible && wide_slide.active() && eb_overdraw_scene()==0)++wide_counts[0];
            field_lines+=eb_overdraw_field_lines();
            replay_lines+=eb_overdraw_replay_lines();
            mismatch_lines+=eb_overdraw_mismatch_lines();
            if(waiting_for_map)++waiting_frames;
            if(eb_overdraw_overlay_lines())++overlay_frames;
            if(eb_overdraw_unsafe_overlay())++overlay_fallbacks;
            masked_tiles+=eb_overdraw_masked_tiles();
            recovered_objects+=eb_overdraw_restored_objects();
            const auto duration=run_end-began;
            wide_time+=duration;
            wide_peak=std::max(wide_peak,duration);
            ++wide_frames;
        }
#endif
        const uint64_t control_start=profiling?clock_us():0;
        if(!fast||qmenu.settings.fast_audio)audio.end_frame();
        if(profiling)timing.audio_control+=clock_us()-control_start;
        ++frame_count;
        const uint64_t after=sceKernelGetProcessTimeWide(),duration=after-began;longest=std::max(longest,duration);if(duration>uint64_t(1500000.0/core_fps))++slow_frames;
        if(fast && qmenu.settings.fast_audio){++fast_frames;if(after-fast_start>=100000){const double achieved=std::clamp(fast_frames*1000000.0/(core_fps*(after-fast_start)),.5,double(settings.fast_speed));audio.set_accelerated(achieved);fast_frames=0;fast_start=after;}}
        if(after-last_fps>=1000000){measured_fps=float((frame_count-base_frames)*1000000.0/(after-last_fps));base_frames=frame_count;last_fps=after;}
        static constexpr unsigned auto_seconds[]{30,60,120,180,240,300,600};
        if(auto_enabled&&!fast&&duration<uint64_t(900000.0/core_fps))auto_healthy=std::min(auto_healthy+1,120u);else auto_healthy=0;
        const uint64_t storage_start=profiling?clock_us():0;
        if(quick::auto_worker_available&&auto_enabled&&auto_healthy>=120&&auto_elapsed>=uint64_t(auto_seconds[auto_interval])*1000000&&after>=auto_retry){
            auto_retry=after+10000000;auto_healthy=0;if(auto_worker.submit())qmenu.auto_save_started();else log_writer.submit("automatic checkpoint not queued (busy or incompatible)\n");}

        if(after-last_save>=5000000){if(sram_ok&&!store_sram())log_writer.submit("SRAM write failed\n");last_save=after;}
        uint64_t wake=clock_us();
        if(profiling){
            timing.maintenance+=wake-run_end;
            timing.storage+=wake-storage_start;
        }
        deadline=eb::advance_deadline(deadline,core_fps,fast?settings.fast_speed:1,wake);
        const uint64_t sleep_start=wake;
        while(!power_changed&&double(wake)<deadline){sceKernelDelayThreadCB(unsigned(deadline-double(wake)));wake=clock_us();}
        if(profiling){
            timing.idle+=wake-sleep_start;
            if(wake-last_log>=5000000){
                log_stats("periodic",wake-start);
                last_log=wake;
            }
        }
    }
    audio.close(true);if(quick::menu_media_available)media::stop_menu_audio();
    auto_worker.close();if(auto_worker.poll()<0)log_writer.critical("automatic checkpoint worker failed\n");
    if(qmenu.dirty)store_menu_settings();
    if(settings.auto_resume&&sram_ok){if(!safe_auto_replace(retro_serialize_size())||!state_save(5))log_writer.critical("auto checkpoint failed or existing checkpoint incompatible; preserved\n");else save_thumbnail(5);}
    if(sram_ok&&!store_sram())log_writer.critical("final SRAM write failed\n");
    log_stats("exit",sceKernelGetProcessTimeWide()-start);log_writer.close();
    if(power_slot>=0)scePowerUnregisterCallback(callback);
    if(callback>=0)sceKernelDeleteCallback(callback);
    retro_unload_game();retro_deinit();front::stop_touch();if(rendered)vita2d_wait_rendering_done();
    for(auto& slot:qmenu.slots)if(slot.thumbnail)vita2d_free_texture(slot.thumbnail);
    if(texture)vita2d_free_texture(texture);
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    if(wide_texture)vita2d_free_texture(wide_texture);
#endif
    qmenu.shutdown();vita2d_fini();sceKernelExitProcess(0);return 0;
}
