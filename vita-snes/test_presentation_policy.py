# SPDX-License-Identifier: GPL-2.0-only
# Exercise the actual observer with synthetic flags; host replays test real scenes.
from pathlib import Path
import subprocess
r=Path(__file__).resolve().parent.parent
s=(r/'vita-snes/overdraw.c').read_text()
policy=s[s.index('static unsigned scene ='):s.index('// The USA game')]+s[s.index('static void update_scene('):s.index('// The 32-column')]
head=r'''#include <cassert>
#include <cstring>
#include <cstdint>
#define READ_2BYTES(p) (unsigned((p)[0])|(unsigned((p)[1])<<8))
struct {unsigned char RAM[131072];} Memory;
struct {unsigned Brightness=15;} PPU;
constexpr unsigned rows=224;bool layout_valid=true;
bool field_layout(unsigned,unsigned){return layout_valid;}
'''
test=r'''
void w(unsigned a,unsigned v){Memory.RAM[a]=v;Memory.RAM[a+1]=v>>8;}
void frame(){unsigned char before[131072];std::memcpy(before,Memory.RAM,sizeof before);update_scene(0,224);assert(!std::memcmp(before,Memory.RAM,sizeof before));}
void field(){for(int i=0;i<6;++i)frame();assert(scene==0);}
int main(){
 std::memset(Memory.RAM,0x55,sizeof Memory.RAM);layout_valid=false;frame();assert(scene==1);
 std::memset(Memory.RAM,0,sizeof Memory.RAM);layout_valid=true;Memory.RAM[0x98a3]=Memory.RAM[0x98a4]=1;w(0x88e0,65535);field();
 w(0x5d74,1);w(0x88e0,0x1234);frame();assert(scene==0); // ordinary UI/locked input
 w(0x4dba,1);frame();assert(scene==2);
 w(0x4dba,0);w(0x5d60,120);frame();assert(scene==2);
 w(0x5d60,0);w(0x4dc2,65535);w(0x9643,1);frame();assert(scene==3);
 w(0x9643,0);frame();assert(scene==2); // cleanup still owned
 w(0x4dc2,0);layout_valid=false;frame();assert(scene==3);
 layout_valid=true;for(int i=0;i<10;++i)frame();assert(scene==3); // exit UI still present
 w(0x88e0,65535);field();
 w(0x98a5,2);frame();assert(scene==4);w(0x98a5,0);field();
 w(0x98a5,1);w(0x98a7,20);frame();assert(scene==4);
 w(0x98a7,0);w(0x98a5,0);field();
 eb_overdraw_reset_scene();assert(scene==1);update_scene(224,224);assert(scene_stable==0);for(int i=0;i<5;++i)frame();assert(scene==1);frame();assert(scene==0);
}
'''
out=r/'build-presentation-tests';out.mkdir(exist_ok=True);(out/'policy.cpp').write_text(head+policy+test)
subprocess.run(['c++','-std=c++17','-fsanitize=address,undefined',str(out/'policy.cpp'),'-o',str(out/'policy')],check=True)
subprocess.run([str(out/'policy')],check=True)
print('Observer: startup, contact/swirl, battle/exit hold, dialogue exclusion, camera modes, state reset, read-only memory passed')
