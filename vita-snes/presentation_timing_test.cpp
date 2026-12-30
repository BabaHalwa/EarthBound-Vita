// SPDX-License-Identifier: GPL-2.0-only
#include "wide_slide.h"
#include <cassert>
#include <cmath>
int main(){
 eb::WideSlide s;uint64_t now=1000;s.update(now,false);assert(s.border()==43);
 auto frame=[&](bool open){now+=16667;s.update(now,open);};
 for(int i=0;i<30;++i)frame(false);assert(!s.active());
 float previous=s.border();frame(true);assert(s.border()<previous&&s.border()>42);
 for(int i=0;i<22;++i)frame(true);assert(s.border()==0);
 for(int i=0;i<7;++i)frame(false);float mid=s.border();assert(mid>0&&mid<43);
 frame(true);assert(s.border()<mid&&s.border()>0); // reverse without snapping
 auto before=s.closed;now+=5000000;s.pause(now);frame(true);assert(before-s.closed<=16667);
 for(int i=0;i<30;++i)frame(true);assert(s.border()==0);
 now+=5000000;s.update(now,false);assert(s.closed<=50000); // stall cap
 s={};assert(s.border()==43);s.update(now,true);assert(s.border()==43);frame(true);assert(s.border()>42);
 for(int i=0;i<22;++i)frame(true);assert(s.border()==0);
}
