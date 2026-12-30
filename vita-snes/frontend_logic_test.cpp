// SPDX-License-Identifier: GPL-2.0-only
#include "frontend_logic.h"
#include "state_container.h"
#include <cassert>
#include <cstdio>
int main(){
    eb::Settings s;assert(s.valid());
    unsigned physical[12];for(unsigned i=0;i<12;++i)physical[i]=1u<<i;
    for(unsigned i=0;i<12;++i)assert(eb::map_buttons(s,physical[i],physical)==(1u<<i));
    std::swap(s.mapping[0],s.mapping[1]);assert(eb::map_buttons(s,physical[1],physical)==1u);s=eb::Settings{};s.mapping[0]=s.mapping[1];assert(!s.valid());s=eb::Settings{};s.fast_speed=6;assert(!s.valid());
    eb::Chord c; bool toggle=false; constexpr unsigned st=1,se=2;
    assert(c.update(st,st,se,toggle)==0&&!toggle);assert(c.update(st|se,st,se,toggle)==0&&toggle);assert(c.update(st,st,se,toggle)==0&&!toggle);assert(c.update(0,st,se,toggle)==0);
    assert(c.update(st,st,se,toggle)==0);assert(c.update(0,st,se,toggle)==st&&!toggle);
    assert(c.update(se,st,se,toggle)==0);assert(c.update(se,st,se,toggle)==0);assert(c.update(se,st,se,toggle)==se);assert(c.update(se,st,se,toggle)==se);assert(c.update(0,st,se,toggle)==0);
    assert(eb::advance_deadline(0,60,1,20000)<20000);
    assert(eb::advance_deadline(0,60,1,200000)==200000);
    auto r=eb::display_rect(256,224,1);assert(r.w==512&&r.h==448);r=eb::display_rect(256,224,2);assert(r.w==960&&r.h==544);
    std::array<uint8_t,32> rom{};std::vector<uint8_t> data(1024,7);eb::StateHeader h;h.rom=rom;h.size=data.size();h.checksum=eb::state_crc(h,data);assert(eb::state_valid(h,rom,data.size(),data));
    data[4]^=1;assert(!eb::state_valid(h,rom,data.size(),data));data[4]^=1;rom[0]=1;assert(!eb::state_valid(h,rom,data.size(),data));rom[0]=0;h.core++;assert(!eb::state_valid(h,rom,data.size(),data));
    std::puts("frontend input, scaling, and state identity/corruption tests passed");
}
