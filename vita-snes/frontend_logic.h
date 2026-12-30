// SPDX-License-Identifier: GPL-2.0-only
// SNES adaptations of gpsp-native quick-menu input and settings patterns.
#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
namespace eb {
struct Settings {
    uint32_t magic=0x31534245, version=1;
    uint8_t mapping[12]={0,1,2,3,4,5,6,7,8,9,10,11};
    uint8_t display=0, linear=0, volume=100, analog=1, touch=1, fast_speed=2, auto_resume=0, reserved=0;
    bool valid() const {
        if(magic!=0x31534245 || version!=1 || display>2 || linear>1 || volume>100 || analog>1 || touch>1 || fast_speed<2 || fast_speed>5 || auto_resume>1) return false;
        for(auto a:mapping) if(a>=12) return false;
        for(int i=0;i<12;++i) for(int j=i+1;j<12;++j) if(mapping[i]==mapping[j]) return false;
        return true;
    }
};
inline uint32_t map_buttons(const Settings& settings,uint32_t raw,const unsigned* physical) {
    uint32_t result=0;
    for(unsigned i=0;i<12;++i)if(raw&physical[settings.mapping[i]])result|=1u<<i;
    return result;
}
struct Chord { // Based on quick::ChordInput, with held-button delivery for SNES.
    uint32_t pending=0; bool consumed=false, delivered=false; unsigned frames=0;
    uint32_t update(uint32_t raw,uint32_t start,uint32_t select,bool& toggle,bool deliver_held=true) {
        toggle=false;const uint32_t chord=start|select,pair=raw&chord,other=raw&~chord;
        if(consumed){if(!pair)consumed=false;return other;}
        if(pair==chord){consumed=true;pending=0;frames=0;delivered=false;toggle=true;return other;}
        uint32_t released=0;
        if(pair!=pending){if(pending&&!delivered)released=pending;pending=pair;frames=pair?1:0;delivered=false;}
        else if(pair&&frames<3)++frames;
        if(pair&&deliver_held&&frames>=3)delivered=true;
        return other|released|(delivered?pair:0);
    }
    void reset(){pending=0;consumed=false;delivered=false;frames=0;}
};
inline double advance_deadline(double previous,double fps,unsigned speed,uint64_t now) {
    double next=previous+1000000.0/(fps*speed);
    return double(now)-next>100000?double(now):next;
}
struct Rect {float x,y,w,h;};
inline Rect display_rect(unsigned w,unsigned h,unsigned mode) {
    if(!w||!h)return {0,0,0,0};
    if(mode==2)return {0,0,960,544};
    if(mode==1) { const unsigned scale=std::min(960u/w,544u/h); const float a=float(w*std::max(1u,scale)), b=float(h*std::max(1u,scale)); return {(960-a)/2,(544-b)/2,a,b}; }
    constexpr float a=544.f*4.f/3.f; return {(960-a)/2,0,a,544};
}
}
