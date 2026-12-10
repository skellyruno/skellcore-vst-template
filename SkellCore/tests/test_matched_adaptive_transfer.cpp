#ifdef NDEBUG
#undef NDEBUG
#endif
#include <SkellCore/backends/vocal/MatchedAdaptiveTransfer.h>
#include <cassert>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <limits>
#include <new>
#include <vector>
static bool forbid=false;
void* operator new(std::size_t n){if(forbid)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void*p)noexcept{std::free(p);}
void operator delete[](void*p)noexcept{std::free(p);}
void operator delete(void*p,std::size_t)noexcept{std::free(p);}
void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
int main(){using namespace skellcore::matched;for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){
 AdaptiveTransfer a;AdaptiveTransferSettings s;assert(a.prepare(rate,s));
 for(int i=0;i<1024;++i){float l=.2f*std::sin(i*.017),r=.1f*std::cos(i*.013),x=l,y=r;a.process(l,r);assert(x==l&&y==r);}
 s.enabled=true;s.strength=1;assert(a.prepare(rate,s));
 for(int i=0;i<1024;++i){float l=.2f*std::sin(i*.017),r=.1f*std::cos(i*.013),x=l,y=r;a.process(l,r);assert(x==l&&y==r);}
 // Mid-only and side-only gain, uniform coefficients across frequency bands.
 for(int k=0;k<8;++k)s.weights[k][0]=k%2?-6:6;
 assert(a.prepare(rate,s));float l=0,r=0;for(int i=0;i<int(rate*.1);++i){l=.2f;r=.1f;a.process(l,r);}
 assert(std::abs(l-(.15*std::pow(10.,.3)+.05*std::pow(10.,-.3)))<1e-6);assert(std::abs(r-(.15*std::pow(10.,.3)-.05*std::pow(10.,-.3)))<1e-6);
 for(int k=0;k<8;++k){s.weights[k][1]=-3;s.weights[k][2]=1;s.weights[k][5]=-2;s.weights[k][7]=.5;}
 assert(a.prepare(rate,s));std::vector<std::array<float,2>> out(30000);for(int pass=0;pass<2;++pass){forbid=true;a.reset();for(std::size_t i=0;i<out.size();++i){float x=i==40?std::numeric_limits<float>::infinity():.25f*std::sin(i*.017),y=.2f*std::cos(i*.023);a.process(x,y);assert(std::isfinite(x)&&std::isfinite(y));if(!pass)out[i]={x,y};else assert(out[i][0]==x&&out[i][1]==y);}forbid=false;}
 s.weights[0][0]=25;assert(!a.prepare(rate,s));s.weights[0][0]=0;s.crossover[0]=std::numeric_limits<double>::quiet_NaN();assert(!a.prepare(rate,s));std::printf("%.0f Hz: bypass, unity, M/S gain, adaptive reset, invalid state, allocation tests PASS\n",rate);
 }
 AdaptiveTransfer a;AdaptiveTransferSettings s;s.enabled=true;s.strength=1;for(auto& row:s.weights)row={1,-2,1,1,-1,2,1,.5};assert(a.prepare(44100,s));auto start=std::chrono::steady_clock::now();float l=0,r=0;for(int i=0;i<441000;++i){l=.2f*std::sin(i*.01);r=.1f*std::cos(i*.023);a.process(l,r);}auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();std::printf("10s isolated stage wall seconds %.6f checksum %.8f\n",sec,l+r);
}
