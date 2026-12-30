# SPDX-License-Identifier: GPL-2.0-only
from pathlib import Path
import subprocess
s=Path('vita-snes/frontend.cpp').read_text()
a=s.index('        if(!(raw&(SCE_CTRL_SQUARE');b=s.index('#endif',a)
block=s[a:b]
source=r'''#include <cassert>
#define SCE_CTRL_SQUARE 32768
#define SCE_CTRL_LTRIGGER 256
#define SCE_CTRL_RTRIGGER 512
bool square_consumed=false,wide_guides=false;int toggles=0,saves=0;
void toggle_wide(const char*){++toggles;}void store_menu_settings(){++saves;}void message(const char*){}
unsigned run(unsigned raw,unsigned pressed,bool consume_input=false,bool gate=false,int rx=128){
 unsigned filtered=raw;struct {int rx;} pad{rx};
'''+block+r'''
 return filtered;
}
int main(){
 for(unsigned key: {1u,8u,16u,32u,64u,128u,256u,512u,4096u,8192u,16384u,32768u})assert(run(key,key)==key);
 unsigned chord=256|512|32768;assert(run(chord,32768)==0);assert(toggles==1&&saves==1);
 assert(run(chord,0)==0);assert(toggles==1);
 assert(run(256|512,0)==0);assert(run(0,0)==0);
 assert(run(32768,32768)==32768);assert(toggles==1);
 run(0,0);assert(run(chord,32768,false,true)==chord);assert(toggles==1);
}
'''
source='#include <initializer_list>\n'+source
p=Path('build-overdraw-host/shortcut09.cpp');p.write_text(source)
subprocess.run(['c++','-std=c++17',str(p),'-o','build-overdraw-host/shortcut09'],check=True)
subprocess.run(['build-overdraw-host/shortcut09'],check=True)
print('Gameplay chord: all individual buttons preserved; chord consumed through release; no repeats or gated toggle')
