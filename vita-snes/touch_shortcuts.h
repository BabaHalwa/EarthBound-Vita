// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "frontend_input.h"
#include <array>
namespace front {
enum class Shortcut : std::uint8_t { none, menu, fast_forward, fast_speed, integer_scale, scale,
    filter, analog, audio, save_menu, load_menu, quick_save, quick_load, fps,
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    widescreen,
#endif
    count };
inline constexpr const char* shortcut_names[]{"@none","@open_quick_menu","@toggle_fast_forward","@cycle_fast_forward_speed",
    "Toggle Integer Scale","@toggle_screen_scale","Toggle Texture Filter","Toggle Analog Input","@toggle_game_audio",
    "@open_save_state_menu","@open_load_state_menu","@quick_save","@quick_load","@toggle_fps_display",
#ifdef EARTHBOUND_WIDE_EXPERIMENT
    "Toggle Widescreen",
#endif
};
struct ZoneRect { float x,y,w,h; };
inline unsigned zone_count(unsigned layout) { return layout>=5?0:layout==0?2:layout==1?4:layout==4?6:3; }
inline ZoneRect zone_rect(unsigned layout,unsigned zone) {
    if (zone>=zone_count(layout)) return {0,0,0,0};
    if (layout==0) return {float(zone)*.5f,0,.5f,1};
    if (layout==1) return {float(zone%2)*.5f,float(zone/2)*.5f,.5f,.5f};
    if (layout==2) return zone==2?ZoneRect{.5f,0,.5f,1}:ZoneRect{0,float(zone)*.5f,.5f,.5f};
    if (layout==3) return zone==0?ZoneRect{0,0,.5f,1}:ZoneRect{.5f,float(zone-1)*.5f,.5f,.5f};
    return {float(zone%2)*.5f,float(zone/2)/3,.5f,1.f/3};
}
inline int touch_zone(unsigned layout,Point point) {
    if (point.x<0 || point.y<0 || point.x>=960 || point.y>=544) return -1;
    for (unsigned i=0;i<zone_count(layout);++i) {
        const auto r=zone_rect(layout,i);
        if (point.x>=r.x*960 && point.x<(r.x+r.w)*960 &&
            point.y>=r.y*544 && point.y<(r.y+r.h)*544) return i;
    }
    return -1;
}
struct TouchBinding { Shortcut single=Shortcut::none,dual=Shortcut::none; };
struct TouchConfig {
    std::uint8_t layout=0;
    std::array<std::array<TouchBinding,6>,5> bindings{};
    TouchConfig() {
        bindings[0][0].dual=Shortcut::fast_forward;
        bindings[0][1].dual=Shortcut::menu;
    }
    bool valid() const {
        if (layout>=5) return false;
        for (const auto& bank:bindings) for (const auto& b:bank)
            if (b.single>=Shortcut::count || b.dual>=Shortcut::count) return false;
        return true;
    }
    bool repair() {
        bool changed=false;
        if (layout>=5) { layout=0; changed=true; }
        for (auto& bank:bindings) for (auto& binding:bank) {
            if (binding.single>=Shortcut::count) { binding.single=Shortcut::none; changed=true; }
            if (binding.dual>=Shortcut::count) { binding.dual=Shortcut::none; changed=true; }
        }
        return changed;
    }
};
struct TouchTrigger { Shortcut action=Shortcut::none; unsigned zone=0; bool dual=false; };
class ZoneGestures {
public:
    void reset() { *this=ZoneGestures{}; blocked=true; }
    TouchTrigger update(const TouchConfig& config,unsigned count,unsigned finger,Point p,std::uint64_t now) {
        const auto zones=zone_count(config.layout);
        if (!zones || (down && (zone<0 || unsigned(zone)>=zones)) || (pending>=0 && unsigned(pending)>=zones)) {
            reset(); return {};
        }
        if (blocked) { if (!count) blocked=false; return {}; }
        if (count>1 || (down && count && finger!=id)) { reset(); return {}; }
        TouchTrigger result;
        const int next=count?touch_zone(config.layout,p):-1;
        if (pending>=0 && ((!down && count && next!=pending) || now-lifted>400000)) {
            const auto action=config.bindings[config.layout][pending].single;
            result={action,unsigned(pending),false};
            pending=-1;
        }
        if (!count) {
            if (down) {
                if (valid && now-start<=400000) {
                    if(second){result={config.bindings[config.layout][zone].dual,unsigned(zone),true};pending=-1;down=false;second=false;return result;}
                    const auto binding=config.bindings[config.layout][zone];
                    if (binding.dual!=Shortcut::none) { pending=zone; lifted=now; }
                    else result={binding.single,unsigned(zone),false};
                }
                down=false;second=false;
            }
            return result;
        }
        if (down) {
            if (next!=zone || now-start>400000 || (p.x-origin.x)*(p.x-origin.x)+(p.y-origin.y)*(p.y-origin.y)>48.f*48.f) {valid=false;if(second)pending=-1;}
            return result;
        }
        if (next>=0 && pending==next && now-lifted<=400000) {
            second=true; pending=-1;
        }
        origin=p; down=true; id=finger; zone=next; start=now; valid=next>=0;
        return result;
    }
private:
    Point origin{};
    bool down=false,blocked=false,valid=false,second=false;
    unsigned id=0;
    int zone=-1,pending=-1;
    std::uint64_t start=0,lifted=0;
};
}
