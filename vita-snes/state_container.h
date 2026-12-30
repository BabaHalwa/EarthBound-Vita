// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <array>
#include <vector>
#include <cstdint>
#include <cstring>
#include <zlib.h>
namespace eb {
// Core data is ABI-specific. Files are accepted only for the pinned 2005 core and exact ROM.
struct StateHeader {
    uint32_t magic=0x54534245, version=1, core=0xa79dfe90, size=0, checksum=0;
    std::array<uint8_t,32> rom{};
};
inline uint32_t state_crc(StateHeader h,const std::vector<uint8_t>& bytes) {
    h.checksum=0; auto c=crc32(0,reinterpret_cast<const Bytef*>(&h),sizeof h);
    return crc32(c,bytes.data(),bytes.size());
}
inline bool state_valid(const StateHeader& h,const std::array<uint8_t,32>& rom,size_t expected,const std::vector<uint8_t>& data) {
    return h.magic==0x54534245 && h.version==1 && h.core==0xa79dfe90 && h.rom==rom &&
        expected>0 && expected<=2*1024*1024 && h.size==expected && data.size()==expected && h.checksum==state_crc(h,data);
}
}
