// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <algorithm>
#include <cstdint>

namespace eb {
// Same 350 ms smoothstep as gpsp-native's CinematicBorders.
// The center stays fixed while the two black masks move.
struct WideSlide {
    static constexpr unsigned duration = 350000;
    unsigned closed = duration;
    uint64_t last = 0;

    void pause(uint64_t now) { last=now; }
    void update(uint64_t now, bool opening) {
        const unsigned elapsed = last && now >= last
            ? unsigned(std::min<uint64_t>(now-last, 50000)) : 0;
        last = now;
        if (opening) closed -= std::min(closed,elapsed);
        else closed = std::min(duration, closed+elapsed);
    }
    float border() const {
        float t = float(closed)/duration;
        return 43.f*t*t*(3.f-2.f*t);
    }
    bool active() const { return closed < duration; }
};
}
