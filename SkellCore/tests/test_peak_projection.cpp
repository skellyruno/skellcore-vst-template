#ifdef NDEBUG
#undef NDEBUG
#endif
#include "PeakProjection4x.h"
#include "PeakProjection4xReference.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <random>
#include <vector>
using namespace skellcore::matched;
static double measured(const std::vector<std::array<float,2>>& samples) {
    double peak=0.;
    for(std::size_t n=0;n<samples.size()*4+81;++n){
        for(std::size_t c=0;c<2;++c){
            double z=0.;
            for(std::size_t k=n%4;k<81;k+=4)if(k<=n&&(n-k)/4<samples.size()) z+=samples[(n-k)/4][c]*peakProjection4xKernel[k];
            peak=std::max(peak,std::abs(z));
        }
    }
    return peak;
}
int main() {
    std::mt19937 rng(188);std::uniform_real_distribution<float> random(-4.f,4.f);
    const double pi=std::acos(-1.);
    float worst=0.; std::size_t tests=0,limited=0;
    for(int family=0;family<8;++family)for(int setting=0;setting<35;++setting){
        PeakProjection4x model; PeakProjection4xReference original; assert(original.prepare(-1.25));
        assert(!model.prepare(0.));
        assert(model.prepare(-1.25));
        std::vector<std::array<float,2>> out;out.reserve(4096);
        for(int i=0;i<4096;++i){
            const float t=float(i),p=setting/35.f;
            float l=0.f,r=0.f;
            switch(family){
                case 0:l=.17f*std::sin(t*p);r=-l;break;
                case 1:l=2.f*std::sin((.18f+.75f*p)*float(pi)*t+1.7f*p);r=-1.3f*l;break;
                case 2:l=((i+setting)%4<2)?3.f:-3.f;r=(i%2)?6.f:-6.f;break;
                case 3:l=random(rng);r=random(rng);break;
                case 4:l=(i%71==setting)?12.f:0.f;r=(i%91==setting)?-11.f:0.f;break;
                case 5:l=std::sin(t*.8381f+3.7f*p)*std::sin(t*.0713f)*3.f;r=std::cos(t*.663f)*l;break;
                case 6:l=i>1000&&i<1020?8.f:0.f;r=i>2500&&i<2522?-4.f:0.f;break;
                default:l=i%2?std::numeric_limits<float>::infinity():std::numeric_limits<float>::quiet_NaN();r=0.f;break;
            }
            const auto y=model.process(l,r);
            assert(y==original.process(l,r));
            assert(std::isfinite(y[0])&&std::isfinite(y[1]));
            if(family==0)assert(y[0]==l&&y[1]==r);
            if(std::isfinite(l)&&l!=y[0])++limited;
            if(y[0]&&y[1]&&l&&r)assert(std::abs(y[0]/l-y[1]/r)<1e-6);
            out.push_back(y);
        }
        const float db=float(20*std::log10(std::max(1e-20,measured(out))));
        assert(db<=-1.25f+1e-5f);
        worst=std::min(worst,0.f);
        if(!tests||db>worst)worst=db;
        model.reset();
        assert((model.process(0,0)==std::array<float,2>{}));
        ++tests;
    }
    std::printf("%zu synthetic cases; worst %.6f dBTP (matching kernel); %zu constrained samples; benign input exact\n",tests,worst,limited);
}
