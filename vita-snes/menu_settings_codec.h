// SPDX-License-Identifier: GPL-2.0-only
// Versions describe the payload length; v1 predates the appended theme byte.
#pragma once
#include "quick_menu.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <zlib.h>
namespace eb {
static_assert(std::is_trivially_copyable<quick::Settings>::value,"Settings must remain byte-copyable");
static_assert(alignof(quick::Settings)==1,"Legacy settings migration assumes byte alignment");
constexpr size_t old_menu_settings_size=offsetof(quick::Settings,theme);
static_assert(old_menu_settings_size==116,"Unexpected 00.04 settings layout; write a new migration");
#ifdef EARTHBOUND_WIDE_EXPERIMENT
constexpr unsigned menu_version=3;
static_assert(offsetof(quick::Settings,widescreen)==117,"Unexpected theme settings layout");
#else
constexpr unsigned menu_version=2;
#endif
constexpr size_t config_header_size=4*sizeof(uint32_t);
constexpr size_t config_size=(config_header_size+sizeof(quick::Settings)+3)&~size_t(3);
using ConfigBytes=std::array<uint8_t,config_size>;
inline ConfigBytes encode_menu_settings(const quick::Settings& settings){
    ConfigBytes out{};
    const uint32_t header[]{0x51424553,menu_version,unsigned(sizeof settings),unsigned(crc32(0,reinterpret_cast<const Bytef*>(&settings),sizeof settings))};
    std::memcpy(out.data(),header,sizeof header);std::memcpy(out.data()+sizeof header,&settings,sizeof settings);return out;
}
inline bool decode_menu_settings(const uint8_t* input,size_t n,quick::Settings& settings){
    if(!input||n<config_header_size)return false;
    uint32_t h[4];std::memcpy(h,input,sizeof h);
    const bool old=h[1]==1&&h[2]==old_menu_settings_size;
    const bool themed=h[1]==2&&h[2]==old_menu_settings_size+1;
    const bool current=h[1]==menu_version&&h[2]==sizeof(quick::Settings);
    if(h[0]!=0x51424553||(!old&&!themed&&!current)||n!=((config_header_size+size_t(h[2])+3)&~size_t(3)))return false;
    if(crc32(0,input+config_header_size,h[2])!=h[3])return false;
    quick::Settings restored{};std::memcpy(&restored,input+config_header_size,h[2]);
    if(!restored.valid())return false;
    settings=restored;return true;
}
}
