// SPDX-License-Identifier: GPL-2.0-only
#include "audio_stream.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace gpsp_audio;
int main() {
    constexpr unsigned rate = 32040;
    std::vector<int16_t> pcm(rate * 2 * 2);
    for (unsigned i = 0; i < rate * 2; ++i) {
        pcm[2*i] = int16_t(12000 * std::sin(6.283185307179586 * 1000 * i / rate));
        pcm[2*i+1] = -pcm[2*i];
    }
    auto convert = [&](bool chunked, int correction) {
        Resampler r; r.start(rate); r.set_correction(correction);
        std::vector<Frame> output;
        const unsigned chunks[] = {533, 534, 1, 137, 799};
        for (unsigned pos=0, i=0; pos < rate*2; ++i) {
            const unsigned n = std::min(rate*2-pos, chunked ? chunks[i%5] : rate*2);
            r.push(pcm.data()+pos*2, n, [&](Frame f) { output.push_back(f); }); pos+=n;
        }
        return output;
    };
    auto nominal = convert(false, 0);
    assert(nominal.size() == 96000);
    assert(nominal == convert(true, 0));
    auto faster = convert(true, correction_limit), slower = convert(true, -correction_limit);
    assert(faster.size() < nominal.size() && slower.size() > nominal.size());
    assert(faster == convert(false, correction_limit));
    for (size_t i=100; i<nominal.size(); ++i) assert(std::abs(int(nominal[i][0])+int(nominal[i][1])) <= 1);
    Ring ring; unsigned accepted=0, rejected=0;
    ring.produce([&](auto append) { for (unsigned i=0; i<capacity+20; ++i) (append({int16_t(i), int16_t(-int(i))}) ? accepted : rejected)++; });
    assert(accepted == capacity && rejected == 20 && ring.depth() == capacity);
    Block block{}; unsigned n=0;
    while (ring.pop(block)) for (auto f : block) { assert(f[0] == int16_t(n)); ++n; }
    assert(n == capacity && ring.depth() == 0);
    std::printf("SNES audio: 32040 Hz stereo split batches match; output=%zu corrected=%zu/%zu; ring order and overflow pass\n", nominal.size(), faster.size(), slower.size());
}
