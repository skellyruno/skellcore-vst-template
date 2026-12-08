#ifdef NDEBUG
#undef NDEBUG
#endif
#include <SkellCore/backends/vocal/MatchedVocalFinish.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <vector>
static bool forbid=false;
void* operator new(std::size_t n){if(forbid)std::abort();if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
int main(){using namespace skellcore::matched;double worst=0;for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){
    VocalFinish f;VocalFinishSettings s;assert(f.prepare(rate,s));
    for(int i=0;i<1000;++i){float l=.2f*std::sin(i*.013),r=.1f*std::cos(i*.023),a=l,b=r;f.process(l,r);assert(l==a&&r==b);}
    s.enabled=true;assert(f.prepare(rate,s));
    for(int i=0;i<1000;++i){float l=.2f*std::sin(i*.013),r=.1f*std::cos(i*.023),a=l,b=r;f.process(l,r);assert(l==a&&r==b);}
    // Independent static M/S controls and no lookahead. All bands equal.
    s.midDb.fill(-6);s.sideDb.fill(6);assert(f.prepare(rate,s));
    for(int i=0;i<1000;++i){float l=i==0?.2f:0,r=i==0?.1f:0;f.process(l,r);const double a=i==0?.15*std::pow(10.,-.3)+.05*std::pow(10.,.3):0.,b=i==0?.15*std::pow(10.,-.3)-.05*std::pow(10.,.3):0.;worst=std::max({worst,std::abs(l-a),std::abs(r-b)});assert(std::abs(l-a)<1e-7&&std::abs(r-b)<1e-7);}
    s.midDb={0,2,-3};s.sideDb={-4,1,6};s.slope={-.5,.3,-.8};s.threshold={-35,-25,-45};assert(f.prepare(rate,s));std::vector<std::array<float,2>> out(30000);
    for(int pass=0;pass<2;++pass){f.reset();forbid=true;for(std::size_t i=0;i<out.size();++i){float l=.2f*std::sin(i*.013),r=.1f*std::cos(i*.023);if(i==100)l=std::numeric_limits<float>::infinity();f.process(l,r);assert(std::isfinite(l)&&std::isfinite(r));if(!pass)out[i]={l,r};else assert(out[i][0]==l&&out[i][1]==r);}forbid=false;}
    s.sideDb[1]=std::numeric_limits<double>::quiet_NaN();assert(!f.prepare(rate,s));
    std::printf("%.0f Hz bypass/unity, mid-side impulse, adaptive reset, finite, allocation checks pass\n",rate);
}std::printf("maximum static impulse error %.9g\n",worst);}
