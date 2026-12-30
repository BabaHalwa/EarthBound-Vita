// SPDX-License-Identifier: GPL-2.0-only
// All colors are Vita2D RGBA8 (red in the low byte).
#pragma once
#include <array>
#include <cstdint>
namespace eb {
constexpr uint32_t rgb(unsigned r,unsigned g,unsigned b){return r|(g<<8)|(b<<16)|0xff000000u;}
struct MenuPalette {uint32_t deep,burgundy,berry,cream,rose,sunflower,shadow;};
struct Theme {const char* name;MenuPalette colors;};
inline constexpr std::array<Theme,12> themes{{
 {"Mother 3",{rgb(80,21,32),rgb(121,28,48),rgb(173,53,71),rgb(255,237,204),rgb(234,190,176),rgb(232,188,70),rgb(50,14,23)}},
 {"Onett Blue",{rgb(23,43,85),rgb(40,74,120),rgb(43,80,130),rgb(255,250,242),rgb(238,232,221),rgb(247,215,107),rgb(8,15,30)}},
 {"Ness Stripe",{rgb(23,45,98),rgb(40,75,140),rgb(43,81,151),rgb(255,250,242),rgb(238,232,221),rgb(240,199,67),rgb(8,16,34)}},
 {"Magicant Pink",{rgb(79,40,95),rgb(124,73,116),rgb(134,79,125),rgb(255,250,242),rgb(238,232,221),rgb(255,210,233),rgb(28,14,33)}},
 {"PSI Glow",{rgb(36,32,77),rgb(68,59,125),rgb(73,64,135),rgb(255,250,242),rgb(238,232,221),rgb(108,228,223),rgb(13,11,27)}},
 {"Saturn Valley",{rgb(68,56,45),rgb(95,81,62),rgb(103,87,67),rgb(255,250,242),rgb(238,232,221),rgb(241,203,147),rgb(24,20,16)}},
 {"Fourside Nights",{rgb(17,26,53),rgb(40,53,84),rgb(43,57,91),rgb(255,250,242),rgb(238,232,221),rgb(232,183,93),rgb(6,9,19)}},
 {"Summers Sunset",{rgb(105,61,87),rgb(134,79,82),rgb(145,85,89),rgb(255,250,242),rgb(238,232,221),rgb(255,224,163),rgb(37,21,30)}},
 {"Twoson Forest",{rgb(35,62,56),rgb(58,93,80),rgb(63,100,86),rgb(255,250,242),rgb(238,232,221),rgb(241,212,136),rgb(12,22,20)}},
 {"Happy Happy",{rgb(19,29,80),rgb(41,62,149),rgb(44,67,161),rgb(255,250,242),rgb(238,232,221),rgb(167,203,255),rgb(7,10,28)}},
 {"Starman Silver",{rgb(32,39,53),rgb(85,98,116),rgb(92,106,125),rgb(255,250,242),rgb(238,232,221),rgb(215,244,255),rgb(11,14,19)}},
 {"Dark Mode",{rgb(21,23,30),rgb(41,45,56),rgb(44,49,60),rgb(255,250,242),rgb(238,232,221),rgb(235,207,121),rgb(7,8,11)}}
}};
inline constexpr unsigned theme_count=themes.size();
inline const Theme& theme(unsigned index){return themes[index<theme_count?index:0];}
}
