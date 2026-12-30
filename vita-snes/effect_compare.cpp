// SPDX-License-Identifier: GPL-2.0-only
// Compare transient effects against each core's otherwise identical no-input run.
#include "audio_stream.h"
#include <vector>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <cstdint>
using namespace gpsp_audio;
std::vector<int16_t> read_pcm(const char* path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) throw std::runtime_error("PCM missing");
    const auto n=f.tellg(); if (n<0 || n%4) throw std::runtime_error("bad PCM length");
    std::vector<int16_t> v(size_t(n)/2); f.seekg(0); f.read(reinterpret_cast<char*>(v.data()), n); return v;
}
std::vector<Frame> resample(const std::vector<int16_t>& v) {
    Resampler r; r.start(32040); std::vector<Frame> out;
    r.push(v.data(),v.size()/2,[&](Frame f){out.push_back(f);}); return out;
}
std::vector<double> residual(const std::vector<int16_t>& a,const std::vector<int16_t>& b) {
    size_t n=std::min(a.size(),b.size())/2; std::vector<double> x(n);
    for(size_t i=0;i<n;++i) x[i]=((int(a[2*i])-int(b[2*i]))+(int(a[2*i+1])-int(b[2*i+1])))*.5;
    return x;
}
std::vector<double> residual(const std::vector<Frame>& a,const std::vector<Frame>& b) {
    size_t n=std::min(a.size(),b.size()); std::vector<double> x(n);
    for(size_t i=0;i<n;++i) x[i]=((int(a[i][0])-int(b[i][0]))+(int(a[i][1])-int(b[i][1])))*.5;
    return x;
}
void compare(const char* label,const std::vector<double>& x,const std::vector<double>& ref,unsigned rate) {
    const int start=rate*2, end=rate*7/2, bound=rate/12, stride=8;
    if (x.size()<size_t(end+bound) || ref.size()<size_t(end+bound)) throw std::runtime_error("short input");
    double best=-2; int bestlag=0; double bestgain=0;
    for(int lag=-bound;lag<=bound;lag+=stride) {
        double xy=0,xx=0,yy=0;
        for(int i=start;i<end;i+=stride) { double a=x[i], b=ref[i+lag]; xy+=a*b; xx+=a*a; yy+=b*b; }
        if(xx && yy && xy/std::sqrt(xx*yy)>best) { best=xy/std::sqrt(xx*yy); bestlag=lag; bestgain=std::sqrt(xx/yy); }
    }
    std::cout<<label<<" correlation="<<best<<" lag_samples="<<bestlag<<" rms_ratio="<<bestgain<<"\n";
}
int main(int argc,char**argv) {
    if(argc!=7) { std::cerr<<"expected old, old-control, plus, plus-control, reference, reference-control PCM paths\n"; return 1; }
    auto o=read_pcm(argv[1]), oc=read_pcm(argv[2]), p=read_pcm(argv[3]), pc=read_pcm(argv[4]), r=read_pcm(argv[5]), rc=read_pcm(argv[6]);
    auto rr=residual(r,rc);
    compare("2005 core vs ref",residual(o,oc),rr,32040); compare("plus core vs ref",residual(p,pc),rr,32040);
    auto rr48=residual(resample(r),resample(rc));
    compare("2005 filtered vs ref",residual(resample(o),resample(oc)),rr48,48000);
    compare("plus filtered vs ref",residual(resample(p),resample(pc)),rr48,48000);
}
