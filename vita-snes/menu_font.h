// SPDX-License-Identifier: GPL-2.0-only
// Font atlas and palette adapted from gpsp-native/quick_menu.cpp.
#pragma once
#include <vita2d.h>
#include <zlib.h>
#include <array>
#include <vector>
#include <cstdio>
#include <cmath>
class MenuFont {
    struct Glyph { uint16_t x,y; uint8_t w,h; int8_t left,top; uint16_t advance; };
    std::array<std::array<Glyph,95>,7> glyphs_{};
    vita2d_texture* atlas_=nullptr;
public:
    bool init() {
        static_assert(sizeof(Glyph)==10);
        auto* f=std::fopen("app0:fonts/strawberry.bin","rb"); if(!f)return false;
        std::vector<unsigned char> packed(96*1024), pixels(768*768);
        bool ok=std::fread(glyphs_.data(),sizeof glyphs_,1,f)==1;
        auto n=std::fread(packed.data(),1,packed.size(),f); ok=ok && std::feof(f) && !std::ferror(f); std::fclose(f);
        uLongf size=pixels.size(); if(!ok||uncompress(pixels.data(),&size,packed.data(),n)!=Z_OK||size!=pixels.size())return false;
        atlas_=vita2d_create_empty_texture(768,768); if(!atlas_)return false;
        auto* dst=static_cast<unsigned*>(vita2d_texture_get_datap(atlas_)); unsigned stride=vita2d_texture_get_stride(atlas_)/4;
        for(unsigned y=0;y<768;++y)for(unsigned x=0;x<768;++x)dst[y*stride+x]=RGBA8(255,255,255,pixels[y*768+x]);
        vita2d_texture_set_filters(atlas_,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR); return true;
    }
    void text(unsigned face,float x,float y,unsigned color,const char* p) const {
        if(!atlas_||face>=7)return;
        for(;*p;++p){unsigned ch=static_cast<unsigned char>(*p); if(ch<32||ch>126)ch='?'; const auto& g=glyphs_[face][ch-32];
            if(g.w&&g.h)vita2d_draw_texture_tint_part(atlas_,std::round(x+g.left),std::round(y+g.top),g.x,g.y,g.w,g.h,color);
            x+=g.advance/64.f;
        }
    }
    void close(){if(atlas_)vita2d_free_texture(atlas_);atlas_=nullptr;}
};
