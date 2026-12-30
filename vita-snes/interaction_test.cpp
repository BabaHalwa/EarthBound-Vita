// SPDX-License-Identifier: GPL-2.0-only
#include "touch_shortcuts.h"
#include "wide_slide.h"
#include <cassert>
int main(){
 front::TouchConfig c;front::ZoneGestures g;
 auto put=[&](unsigned n,float x,float y,unsigned t){return g.update(c,n,1,{x,y},t);};
 put(1,40,40,1000);put(1,65,50,21000);put(0,65,50,41000);
 assert(put(1,400,400,141000).action==front::Shortcut::none);
 assert(put(0,400,400,181000).dual);
 g.reset();put(0,0,0,200000);
 put(1,40,40,210000);put(0,40,40,240000);
 put(1,400,400,300000);put(1,300,400,340000);
 assert(put(0,300,400,360000).action==front::Shortcut::none);
 g.reset();put(0,0,0,400000);
 put(1,40,40,410000);put(0,40,40,440000);
 put(1,600,400,500000);assert(put(0,600,400,530000).action==front::Shortcut::none);
 eb::WideSlide s;s.update(100000,true);s.update(116667,true);auto border=s.border();
 s.pause(9000000);s.update(9016667,true);assert(s.border()<border&&s.border()>40);
 for(unsigned i=0;i<30;++i)s.update(9033334+i*16667,true);
 assert(s.border()==0);s.update(9600000,false);assert(s.active());
 for(unsigned i=0;i<30;++i)s.update(9616667+i*16667,false);
 assert(!s.active());
}
