// SPDX-License-Identifier: GPL-2.0-only
#include "themes.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
double luminance(unsigned c){
    auto channel=[](double v){v/=255.;return v<=0.04045?v/12.92:std::pow((v+0.055)/1.055,2.4);};
    return .2126*channel(c&255)+.7152*channel((c>>8)&255)+.0722*channel((c>>16)&255);
}
double contrast(unsigned a,unsigned b){double x=luminance(a),y=luminance(b);if(x>y)std::swap(x,y);return(y+.05)/(x+.05);}
unsigned blend(unsigned foreground,unsigned background,double alpha){
    unsigned result=0xff000000u;
    for(unsigned shift: {0u,8u,16u}){double a=(foreground>>shift)&255,b=(background>>shift)&255;result|=unsigned(std::lround(alpha*a+(1-alpha)*b))<<shift;}
    return result;
}
int main(){
    assert(eb::theme_count==12 && !std::strcmp(eb::theme(0).name,"Mother 3"));
    const auto& old=eb::theme(0).colors;
    assert(old.deep==eb::rgb(80,21,32)&&old.burgundy==eb::rgb(121,28,48)&&old.berry==eb::rgb(173,53,71)&&old.cream==eb::rgb(255,237,204));
    for(unsigned i=1;i<eb::theme_count;++i){const auto& p=eb::theme(i).colors;
        assert(contrast(p.berry,p.cream)>=4.5);assert(contrast(p.berry,p.rose)>=4.5);
        assert(contrast(p.berry,p.sunflower)>=4.5);assert(contrast(p.deep,p.cream)>=4.5);
        assert(contrast(p.burgundy,p.cream)>=4.5);assert(contrast(p.deep,p.sunflower)>=4.5);
        assert(contrast(blend(p.rose,p.berry,.8),p.berry)>=3.0);
        assert(contrast(blend(p.burgundy,p.cream,.8),p.cream)>=3.0);
        std::printf("%s text %.2f accent %.2f\n",eb::theme(i).name,contrast(p.berry,p.rose),contrast(p.berry,p.sunflower));
    }
    assert(&eb::theme(255)==&eb::theme(0));
    std::puts("Theme palette contrast and original palette regression passed");
}
