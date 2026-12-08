#ifdef NDEBUG
#undef NDEBUG
#endif
#include "HistoricalSpectralFinish.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
#include <vector>
static bool forbid=false;
void* operator new(std::size_t n){if(forbid)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void*p)noexcept{std::free(p);}void operator delete[](void*p)noexcept{std::free(p);}
void operator delete(void*p,std::size_t)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
using namespace skellcore::matched;
int main(){
 constexpr int n=24000;std::array<std::array<float,2>,n> input{},first{};
 for(int i=0;i<n;++i)input[i]={float(.3*std::sin(i*.07)+.1*std::cos(i*.81)),float(.18*std::cos(i*.12))};
 HistoricalSpectralFinish a,b;HistoricalSpectralSettings s;s.enabled=true;s.strength=.3;
 for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){
  assert(a.prepare(rate,s));assert(a.latency()==0);
  forbid=true;for(auto v:input){auto x=v;a.process(x[0],x[1]);assert(std::abs(x[0]-v[0])<1e-7&&std::abs(x[1]-v[1])<1e-7);}forbid=false;
  auto active=s;for(int c=0;c<2;++c)for(int j=0;j<11;++j)for(int k=0;k<7;++k)active.coefficients[c][j][k]=.15*(c+1)*(j%3-1)*(k+1);
  assert(a.prepare(rate,active)&&b.prepare(rate,active));double diff=0;
  forbid=true;for(int i=0;i<n;++i){auto v=input[i];a.process(v[0],v[1]);assert(std::isfinite(v[0])&&std::isfinite(v[1]));diff+=std::abs(v[0]-input[i][0]);first[i]=v;}forbid=false;assert(diff>0.01);
  a.reset();forbid=true;for(int i=0;i<n;++i){auto v=input[i];a.process(v[0],v[1]);assert(v==first[i]);}forbid=false;
  // Future input cannot change any already-emitted sample.
  forbid=true;for(int i=0;i<n;++i){auto v=input[i];if(i>=n/2)v={0,0};b.process(v[0],v[1]);if(i<n/2)assert(v==first[i]);}forbid=false;
  a.reset();forbid=true;for(int i=0;i<n;++i){float l=0,r=0;a.process(l,r);assert(l==0&&r==0);}forbid=false;
  a.reset();float l=std::numeric_limits<float>::infinity(),r=.1f;a.process(l,r);assert(std::isfinite(l)&&std::isfinite(r));
  std::printf("%.0f Hz: unity, causal prefix, reset, silence, finite, zero PDC, allocation PASS\n",rate);
 }
 auto invalid=s;invalid.coefficients[0][0][0]=4.01;assert(!a.prepare(44100,invalid));invalid=s;invalid.limitDb=std::numeric_limits<double>::quiet_NaN();assert(!a.prepare(44100,invalid));assert(!a.prepare(31999,s));
 s.enabled=false;assert(a.prepare(44100,s));float l=.1f,r=.2f;a.process(l,r);assert(l==.1f&&r==.2f);
 s.enabled=true;s.strength=0;s.trimDb=0;assert(a.prepare(44100,s));a.process(l,r);assert(l==.1f&&r==.2f);
 std::puts("Invalid settings and explicit bypass PASS");
}
