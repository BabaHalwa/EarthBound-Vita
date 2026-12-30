#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
from pathlib import Path
import os, sys, subprocess, tempfile
os.chdir(Path(__file__).resolve().parent.parent)
p=Path('build-earthbound/test-menu'); p.mkdir(parents=True,exist_ok=True)
inc=p/'include';inc.mkdir(exist_ok=True)
(inc/'psp2').mkdir(exist_ok=True)
(inc/'psp2'/'ctrl.h').write_text(r'''#pragma once
#define SCE_CTRL_SELECT 1
#define SCE_CTRL_START 8
#define SCE_CTRL_UP 16
#define SCE_CTRL_DOWN 64
#define SCE_CTRL_LEFT 128
#define SCE_CTRL_RIGHT 32
#define SCE_CTRL_LTRIGGER 256
#define SCE_CTRL_RTRIGGER 512
#define SCE_CTRL_TRIANGLE 4096
#define SCE_CTRL_CIRCLE 8192
#define SCE_CTRL_CROSS 16384
#define SCE_CTRL_SQUARE 32768
''')
base=r'''#pragma once
#include <vector>
#define RGBA8(r,g,b,a) ((unsigned(r)&255)|((unsigned(g)&255)<<8)|((unsigned(b)&255)<<16)|((unsigned(a)&255)<<24))
#define SCE_GXM_TEXTURE_FILTER_LINEAR 1
struct vita2d_texture { unsigned w,h,id; std::vector<unsigned> data; };
void vita2d_draw_rectangle(float,float,float,float,unsigned);
void vita2d_draw_line(float,float,float,float,unsigned);
void vita2d_draw_fill_circle(float,float,float,unsigned);
void vita2d_draw_texture_tint_scale(const vita2d_texture*,float,float,float,float,unsigned);
void vita2d_draw_texture_scale(const vita2d_texture*,float,float,float,float);
void vita2d_draw_texture_tint(const vita2d_texture*,float,float,unsigned);
void vita2d_draw_texture_tint_part(const vita2d_texture*,float,float,float,float,float,float,unsigned);
vita2d_texture* vita2d_create_empty_texture(unsigned,unsigned);
void* vita2d_texture_get_datap(vita2d_texture*);
unsigned vita2d_texture_get_stride(const vita2d_texture*);
void vita2d_texture_set_filters(vita2d_texture*,int,int);
void vita2d_free_texture(vita2d_texture*);
int vita2d_get_clipping_enabled();
void vita2d_enable_clipping();
void vita2d_set_clip_rectangle(int,int,int,int);
void vita2d_disable_clipping();
void vita2d_draw_texture_tint_part_scale(const vita2d_texture*,float,float,float,float,float,float,float,float,unsigned);
'''.replace('std::vector<unsigned> data;','std::vector<unsigned> data; unsigned gxm_tex=0;')
base+='''
#include <cstdint>
void vita2d_draw_texture_rotate_hotspot(const vita2d_texture*,float,float,float,float,float);
void vita2d_draw_texture_tint_rotate_hotspot(const vita2d_texture*,float,float,float,float,float,unsigned);
using SceGxmPrimitiveType=int;
struct vita2d_color_vertex {float x,y,z;unsigned color;};
struct vita2d_texture_vertex {float x,y,z,u,v;};
void* vita2d_pool_memalign(unsigned,unsigned);
void* vita2d_pool_malloc(unsigned);
unsigned vita2d_pool_free_space();
void vita2d_pool_reset();
uint16_t* vita2d_get_linear_indices();
unsigned vita2d_texture_get_width(const vita2d_texture*);
unsigned vita2d_texture_get_height(const vita2d_texture*);
'''
(inc/'vita2d.h').write_text(base)
(inc/'shared.h').write_text('')
(inc/'psp2'/'io').mkdir(exist_ok=True)
(inc/'psp2'/'io'/'stat.h').write_text('''#pragma once
#include <sys/stat.h>
using SceIoStat=struct stat;
#define sceIoGetstat ::stat
#define sceIoMkdir mkdir
''')
(inc/'psp2'/'io'/'fcntl.h').write_text('''#pragma once
#include <fcntl.h>
#include <unistd.h>
#include <cstdio>
#define SCE_O_WRONLY O_WRONLY
#define SCE_O_CREAT O_CREAT
#define SCE_O_TRUNC O_TRUNC
#define sceIoOpen open
#define sceIoClose close
#define sceIoWrite write
#define sceIoRename std::rename
#define sceIoRemove unlink
inline int sceIoSyncByFd(int fd,int){return fsync(fd);}
''')
head=r'''
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include "quick_menu.h"
#include "menu_settings_codec.h"
#include "wide_slide.h"
#include "localization.h"
#include <filesystem>
static int _vita2d_context,_vita2d_colorVertexProgram,_vita2d_colorFragmentProgram,
 _vita2d_colorWvpParam,_vita2d_textureVertexProgram,_vita2d_textureFragmentProgram,
 _vita2d_textureTintFragmentProgram,_vita2d_textureWvpParam,_vita2d_textureTintColorParam;
static float _vita2d_ortho_matrix[16];
enum {SCE_GXM_POLYGON_MODE_POINT,SCE_GXM_POLYGON_MODE_LINE,SCE_GXM_POLYGON_MODE_TRIANGLE_FILL,
 SCE_GXM_PRIMITIVE_POINTS,SCE_GXM_PRIMITIVE_LINES,SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,
 SCE_GXM_INDEX_FORMAT_U16,SCE_GXM_PRIMITIVE_TRIANGLE_FAN};
alignas(64) static unsigned char memory[1024*1024];
static void* pool_addr=memory;
static unsigned pool_index=0,pool_size=sizeof memory,failures=0,draws=0,uniform_fault=0;
static bool uncached=false,null_indices=false;
static std::vector<vita2d_texture*> observed_gradients;
void m3_gxm_allocation_failed(){++failures;}
uint16_t* vita2d_get_linear_indices(){static uint16_t indices[65536];return null_indices?nullptr:indices;}
int sceGxmSetVertexProgram(int,int){return 0;}
int sceGxmSetFragmentProgram(int,int){return 0;}
int sceGxmSetFrontPolygonMode(int,int){return 0;}
int sceGxmSetBackPolygonMode(int,int){return 0;}
int sceGxmSetFragmentTexture(int,int,const void*){return 0;}
int sceGxmSetVertexStream(int,int,const void* vertices){assert(vertices);return 0;}
int uniform(void** out){static float data[16];*out=uniform_fault?nullptr:data;return uniform_fault==1?-1:0;}
int sceGxmReserveVertexDefaultUniformBuffer(int,void** out){return uniform(out);}
int sceGxmReserveFragmentDefaultUniformBuffer(int,void** out){return uniform(out);}
int sceGxmSetUniformDataF(void* p,int,int,int,const float*){assert(p);return 0;}
int sceGxmDraw(int,int,int,const void* indices,unsigned count){assert(indices&&count<=65535);++draws;return 0;}
unsigned vita2d_texture_get_width(const vita2d_texture* t){assert(t);return t->w;}
unsigned vita2d_texture_get_height(const vita2d_texture* t){assert(t);return t->h;}
vita2d_texture* vita2d_create_empty_texture(unsigned w,unsigned h){
 if(uncached && w==320 && h==80)return nullptr;
 auto* texture=new vita2d_texture{w,h,0,std::vector<unsigned>(w*h)};
 if(w==128&&h==4)observed_gradients.push_back(texture);
 return texture;
}
void* vita2d_texture_get_datap(vita2d_texture* t){return t->data.data();}
unsigned vita2d_texture_get_stride(const vita2d_texture* t){return t->w*4;}
void vita2d_texture_set_filters(vita2d_texture*,int,int){}
void vita2d_free_texture(vita2d_texture* t){delete t;}
int vita2d_get_clipping_enabled(){return 0;}
void vita2d_enable_clipping(){}
void vita2d_disable_clipping(){}
void vita2d_set_clip_rectangle(int,int,int,int){}
'''
safe=p/'safe'
subprocess.run([sys.executable,'gpsp-native/prepare_vita2d.py',('third-party/libvita2d/libvita2d/source' if Path('third-party/libvita2d').exists() else 'audit-src/libvita2d/libvita2d/source'),str(safe)],check=True)
core=(safe/'vita2d_safe.c').read_text()
core=core[core.index('void *vita2d_pool_malloc('):core.index('void vita2d_set_blend_mode_add')]
draw=(safe/'vita2d_draw_safe.c').read_text()
texture=(safe/'vita2d_texture_safe.c').read_text()
texture=texture[texture.index('static inline void set_texture_program()'):]
test=r'''
int main(){
 quick::Menu menu;assert(menu.init());assert(observed_gradients.size()==eb::theme_count);
 for(unsigned x=0;x<128;++x)assert(observed_gradients[0]->data[x]==RGBA8(121+52*x/127,28+25*x/127,48+23*x/127,255));
 for(unsigned i=0;i<eb::theme_count;++i){assert(observed_gradients[i]->data[0]==eb::theme(i).colors.burgundy);assert(observed_gradients[i]->data[127]==eb::theme(i).colors.berry);}
 menu.settings.motion=2;std::uint64_t now=1000000;
 auto frame=[&](){pool_index=0;now+=300000;menu.animate(now);menu.draw();};
 frame();menu.toggle();frame();
 menu.input(SCE_CTRL_DOWN);assert(menu.input(SCE_CTRL_CROSS)==quick::Action::none);frame();
 assert(menu.input(SCE_CTRL_CROSS)==quick::Action::save);
 menu.slots[0].occupied=true;assert(menu.input(SCE_CTRL_CROSS)==quick::Action::none);frame();
 assert(menu.input(SCE_CTRL_CROSS)==quick::Action::none);frame();
 assert(menu.input(SCE_CTRL_CROSS)==quick::Action::none);frame();
 menu.open_page(quick::Page::display);frame();assert(menu.settings.snes_scale==0);
#ifdef EARTHBOUND_WIDE_EXPERIMENT
 assert(menu.input(SCE_CTRL_SQUARE)==quick::Action::wide_toggle);
 assert(menu.settings.widescreen==1 && menu.dirty);
 // An unsafe overlay closes the masks without changing the saved switch.
 eb::WideSlide slide;
 auto advance_slide=[&](uint64_t target,bool opening){
    if(!slide.last)slide.update(target,opening);
    else while(slide.last<target)slide.update(std::min<uint64_t>(slide.last+25000,target),opening);
 };
 advance_slide(1000000,true);
 advance_slide(1350000,true);
 assert(slide.active() && slide.border()==0);
 advance_slide(1525000,false);
 assert(slide.active() && slide.border()==21.5f);
 advance_slide(1700000,false);
 assert(!slide.active() && menu.settings.widescreen==1);
 advance_slide(1875000,true);
 assert(slide.active() && slide.border()==21.5f);
 advance_slide(2050000,true);
 assert(slide.border()==0);
 menu.input(SCE_CTRL_UP);frame();
 assert(menu.input(SCE_CTRL_CROSS)==quick::Action::wide_toggle && !menu.settings.widescreen);
 assert(menu.input(SCE_CTRL_RIGHT)==quick::Action::wide_toggle && menu.settings.widescreen);
 menu.input(SCE_CTRL_DOWN);frame();
#endif
 menu.input(SCE_CTRL_RIGHT);assert(menu.settings.snes_scale==1);menu.input(SCE_CTRL_DOWN);menu.input(SCE_CTRL_CROSS);assert(menu.settings.linear==1);
 menu.open_page(quick::Page::display);frame();for(int i=0;i<4;++i)menu.input(SCE_CTRL_DOWN);menu.input(SCE_CTRL_CROSS);frame();
 menu.settings.theme=0;menu.open_page(quick::Page::themes);assert(menu.settings.theme==0);menu.input(SCE_CTRL_UP);assert(menu.settings.theme==eb::theme_count-1);frame();
 menu.input(SCE_CTRL_DOWN);menu.settings.theme=0;menu.open_page(quick::Page::themes);assert(menu.settings.theme==0);menu.input(SCE_CTRL_DOWN);assert(menu.settings.theme==1);frame();
 menu.input(SCE_CTRL_CROSS);frame();
 menu.open_page(quick::Page::themes);frame();
 for(unsigned i=0;i<eb::theme_count;++i){
   front::TouchEvent e;e.point={700.f,103.f+32.f*i};e.pressed=e.held=true;menu.touch(e);
   e.pressed=e.held=false;e.released=e.tap=true;menu.touch(e);assert(menu.settings.theme==i);frame();
 }
 menu.input(SCE_CTRL_DOWN);menu.settings.theme=0;menu.open_page(quick::Page::themes);assert(menu.settings.theme==0);menu.input(SCE_CTRL_DOWN);assert(menu.settings.theme==1);frame();
 menu.input(SCE_CTRL_CIRCLE);frame();
 auto encoded=eb::encode_menu_settings(menu.settings);quick::Settings restored{};
 assert(eb::decode_menu_settings(encoded.data(),encoded.size(),restored));assert(restored.theme==1&&restored.snes_scale==1&&restored.linear==1);
 assert(std::memcmp(&restored,&menu.settings,sizeof restored)==0);
 auto* file=std::fopen("theme-settings-test.dat","wb");assert(file);assert(std::fwrite(encoded.data(),1,encoded.size(),file)==encoded.size());assert(std::fclose(file)==0);
 eb::ConfigBytes reloaded{};file=std::fopen("theme-settings-test.dat","rb");assert(file);assert(std::fread(reloaded.data(),1,reloaded.size(),file)==reloaded.size());assert(std::fclose(file)==0);
 assert(eb::decode_menu_settings(reloaded.data(),reloaded.size(),restored)&&restored.theme==1);
 encoded[20]^=1;assert(!eb::decode_menu_settings(encoded.data(),encoded.size(),restored));
 quick::Settings legacy{};legacy.volume=35;legacy.motion=1;legacy.fast_speed=4;legacy.mapping[0]=1;
 std::array<uint8_t,(eb::config_header_size+eb::old_menu_settings_size+3)&~size_t(3)> old{};
 uint32_t hdr[]{0x51424553,1,unsigned(eb::old_menu_settings_size),unsigned(crc32(0,reinterpret_cast<const Bytef*>(&legacy),eb::old_menu_settings_size))};
 std::memcpy(old.data(),hdr,sizeof hdr);std::memcpy(old.data()+sizeof hdr,&legacy,eb::old_menu_settings_size);
 assert(eb::decode_menu_settings(old.data(),old.size(),restored));assert(restored.theme==1&&restored.volume==35&&restored.motion==1&&restored.fast_speed==4&&restored.mapping[0]==1);assert(std::memcmp(&restored,&legacy,eb::old_menu_settings_size)==0);
 old[20]^=1;assert(!eb::decode_menu_settings(old.data(),old.size(),restored));
 auto invalid=menu.settings;invalid.theme=255;auto invalid_file=eb::encode_menu_settings(invalid);assert(!eb::decode_menu_settings(invalid_file.data(),invalid_file.size(),restored));
 assert(!eb::decode_menu_settings(invalid_file.data(),invalid_file.size()-1,restored));
 l10n::select(8,roms::Language::en);assert(std::strcmp(l10n::tr("@frontend_theme"),"Theme")!=0);l10n::select(1,roms::Language::en);
 menu.open_page(quick::Page::controls);frame();menu.input(SCE_CTRL_CROSS);frame();
 menu.input(SCE_CTRL_CROSS);frame();assert(menu.capture_buttons(0));assert(menu.capture_buttons(SCE_CTRL_CIRCLE));frame();
 menu.input(SCE_CTRL_UP);menu.input(SCE_CTRL_CROSS);frame();assert(menu.settings.mapping[0]==1 && menu.settings.mapping[1]==1);
 for(unsigned l=0;l<5;++l){menu.settings.touch.layout=l;menu.open_page(quick::Page::touch);frame();for(int i=0;i<14;++i){menu.input(SCE_CTRL_RIGHT);frame();}}
#ifdef EARTHBOUND_WIDE_EXPERIMENT
 menu.open_page(quick::Page::touch);frame();
 front::TouchEvent icon{};icon.point={511,511};icon.released=icon.tap=true;
 menu.touch(icon);frame();
 assert(menu.settings.touch.bindings[4][0].dual==front::Shortcut::widescreen);
 icon.point={586,511};menu.touch(icon);
 assert(menu.settings.touch.bindings[4][0].dual==front::Shortcut::widescreen);
 auto wide=eb::encode_menu_settings(menu.settings);
 assert(eb::decode_menu_settings(wide.data(),wide.size(),restored));
 assert(restored.widescreen==1 && restored.touch.bindings[4][0].dual==front::Shortcut::widescreen);
 front::ZoneGestures gestures;
 auto tap=[&](unsigned t){
    auto down=gestures.update(restored.touch,1,1,{100,50},t);
    auto up=gestures.update(restored.touch,0,1,{100,50},t+30000);
    return down.action!=front::Shortcut::none?down:up;
 };
 assert(tap(100000).action==front::Shortcut::none);
 auto double_tap=tap(220000);
 assert(double_tap.dual && double_tap.action==front::Shortcut::widescreen);
 assert(gestures.update(restored.touch,0,1,{100,50},800000).action==front::Shortcut::none);
 restored.touch.bindings[4][0]={front::Shortcut::widescreen,front::Shortcut::none};
 auto single_tap=tap(900000);
 assert(!single_tap.dual && single_tap.action==front::Shortcut::widescreen);
 assert(gestures.update(restored.touch,2,1,{100,50},1000000).action==front::Shortcut::none);
 assert(gestures.update(restored.touch,0,1,{100,50},1100000).action==front::Shortcut::none);
 auto old_theme=wide;
 uint32_t header[]{0x51424553,2,117,uint32_t(crc32(0,old_theme.data()+16,117))};
 std::memcpy(old_theme.data(),header,sizeof header);
 auto bad_wide=menu.settings;
 bad_wide.widescreen=2;
 auto invalid_wide=eb::encode_menu_settings(bad_wide);
 assert(!eb::decode_menu_settings(invalid_wide.data(),invalid_wide.size(),restored));
 menu.settings.touch.bindings[4][0].dual=front::Shortcut::fps;
 old_theme=eb::encode_menu_settings(menu.settings);
 header[3]=crc32(0,old_theme.data()+16,117);
 std::memcpy(old_theme.data(),header,sizeof header);
 assert(eb::decode_menu_settings(old_theme.data(),old_theme.size(),restored));
 assert(restored.widescreen==0 && restored.theme==menu.settings.theme && restored.touch.bindings[4][0].dual==front::Shortcut::fps);
#endif
 assert(menu.settings.valid());
 quick::auto_worker_available=true;menu.open_page(quick::Page::system);frame();
 for(int i=0;i<7;++i)menu.input(SCE_CTRL_DOWN);
 auto before=menu.settings.auto_resume;menu.input(SCE_CTRL_RIGHT);assert(menu.settings.auto_resume!=before);
 menu.settings.auto_resume=1;menu.input(SCE_CTRL_DOWN);before=menu.settings.auto_interval;menu.input(SCE_CTRL_LEFT);assert(menu.settings.auto_interval==before-1);
 menu.open_page(quick::Page::system);frame();for(int i=0;i<6;++i)menu.input(SCE_CTRL_DOWN);assert(menu.input(SCE_CTRL_CROSS)==quick::Action::fast_toggle);
 quick::menu_media_available=true;menu.open_page(quick::Page::audio);frame();menu.input(SCE_CTRL_DOWN);before=menu.settings.menu_music;menu.input(SCE_CTRL_CROSS);assert(menu.settings.menu_music!=before);
 menu.shutdown();puts("Adapted menu: themes, settings compatibility, save confirmation, display, mapping, touch editor, autosave, fast-forward and media controls passed");
}
'''
(p/'test.cpp').write_text(head+core+draw+texture+test)
subprocess.run(['c++','-std=c++17',*(['-DEARTHBOUND_WIDE_EXPERIMENT'] if os.getenv('EB_WIDE_TEST') else []),'-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(inc),'-Ivita-snes','-Igpsp-native',str(p/'test.cpp'),'vita-snes/quick_menu.cpp','vita-snes/localization.cpp','-lz','-o',str(p/'test')],check=True)
with tempfile.TemporaryDirectory() as temp:
    os.symlink(Path('gpsp-native/fonts').resolve(),Path(temp)/'app0:fonts')
    subprocess.run([str((p/'test').resolve())],cwd=temp,check=True)
