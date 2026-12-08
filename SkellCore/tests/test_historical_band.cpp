#ifdef NDEBUG
#undef NDEBUG
#endif
#include "HistoricalCascade.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
static bool forbid=false;
#if defined(_MSC_VER)
#define TEST_NOINLINE __declspec(noinline)
#else
#define TEST_NOINLINE __attribute__((noinline))
#endif
TEST_NOINLINE void* operator new(std::size_t n){if(forbid)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
TEST_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
TEST_NOINLINE void operator delete(void*p)noexcept{std::free(p);}
TEST_NOINLINE void operator delete[](void*p)noexcept{std::free(p);}
TEST_NOINLINE void operator delete(void*p,std::size_t)noexcept{std::free(p);}
TEST_NOINLINE void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
using namespace skellcore::matched;
int main(){
    constexpr int count=24000;std::vector<std::array<float,2>> x(count),out(count);
    for(int i=0;i<count;++i)x[i]={float(.23*std::sin(i*.071)+.08*std::cos(i*.173)),float(.12*std::cos(i*.127))};
    auto m=std::make_unique<HistoricalModel>();
    for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){
        // Exact independent R143 85ms mono detector recurrence, identity taps.
        HistoricalModelSettings model;model.kind=3;model.lead=0;model.taps={0,0,1,1,0,0};assert(m->prepare(rate,model));
        double fast=0,slow=0;const double a=-std::expm1(-1000/(rate*3)),b=-std::expm1(-1000/(rate*85));
        forbid=true;for(auto v:x){const float mid=(v[0]+v[1])*.5f;const double power=double(mid)*mid;fast+=a*(power-fast);slow+=b*(power-slow);const double g=std::clamp(std::sqrt(std::max({fast,slow,1e-12}))/.063,.03,30.);const float expect=float(mid*(std::clamp(std::pow(g,-.5),.2,4.)-1));m->process(v[0],v[1]);assert(std::isfinite(v[0])&&std::isfinite(v[1]));if(rate==44100)assert(std::abs(v[0]-expect)<2e-6&&std::abs(v[1]-expect)<2e-6);}forbid=false;
        for(bool stereo:{false,true}){
            HistoricalBandFinish finish;HistoricalBandSettings s;s.midSide=stereo;s.strength=1;assert(finish.prepare(rate,s));
            forbid=true;for(auto v:x){auto y=finish.process(v,v);assert(std::abs(y[0]-v[0])<2e-7&&std::abs(y[1]-v[1])<2e-7);}forbid=false;
            for(auto& band:s.linked)band[0]=1;
            for(auto& band:s.stereo)for(auto& ch:band)ch[0]=1;
            assert(finish.prepare(rate,s));forbid=true;for(int i=0;i<count;++i){out[i]=finish.process(x[i],x[i]);assert(std::isfinite(out[i][0])&&std::isfinite(out[i][1]));}forbid=false;
            // All bands have identical constant gain, so the complementary sum
            // must equal a common smoothed 1 dB gain (not a crossover response).
            const double pole=-std::expm1(-1000/(rate*s.smoothMs));double g=0;
            for(int i=0;i<count;++i){g+=pole*(1-g);const double gain=std::pow(10.,g/20);assert(std::abs(out[i][0]-x[i][0]*gain)<3e-7&&std::abs(out[i][1]-x[i][1]*gain)<3e-7);}
            finish.reset();forbid=true;for(int i=0;i<count;++i)assert(finish.process(x[i],x[i])==out[i]);forbid=false;
            auto bad=s;bad.linked[0][0]=6;assert(!finish.prepare(rate,bad));bad=s;bad.stereo[0][0][0]=std::numeric_limits<double>::quiet_NaN();assert(!finish.prepare(rate,bad));
        }
        std::printf("%.0f Hz: R143 finite (oracle at 44.1k), R146/R151 band unity/common gain, reset, allocation PASS\n",rate);
    }
}
