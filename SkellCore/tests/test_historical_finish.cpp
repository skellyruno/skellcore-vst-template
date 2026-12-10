#ifdef NDEBUG
#undef NDEBUG
#endif
#include "MatchedHistoricalModel.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
static bool forbid=false;
void* operator new(std::size_t n){if(forbid)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void*p)noexcept{std::free(p);}void operator delete[](void*p)noexcept{std::free(p);}
void operator delete(void*p,std::size_t)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
using namespace skellcore::matched;
int main(){
 HistoricalModelSettings s;s.kind=0;s.lead=128;s.taps.resize(129*4);s.taps[128*4]=s.taps[128*4+1]=s.taps[128*4+2]=1;s.taps[128*4+3]=-1;
 s.finish.enabled=s.finish.postEnabled=true;s.finish.preEq={.9f,.1f};s.finish.postEq={1.f,-.1f};s.finish.strength=.5;s.finish.weights={1,-2,1,1,-1,2,1,-1,2,.5,-.5,1,-2};s.finish.sideDb=2;s.finish.clip=.7;s.finish.outputDb=-2;
 HistoricalModel m;assert(m.prepare(44100,s));assert(m.latency()==128);
 constexpr std::size_t n=8192;
 std::vector<std::array<float,2>> x(n),out(n);for(std::size_t i=0;i<n;++i)x[i]={float(.3*std::sin(i*.071)),float(.15*std::cos(i*.123))};
 std::array<std::array<double,4>,2> e{};constexpr std::array<double,4> ms{3,25,100,400};std::array<double,4> a{};for(int j=0;j<4;++j)a[j]=-std::expm1(-1000/(44100*ms[j]));double db=0,err=0;std::array<float,2> previous{},last{};
 // Independent direct two-tap FIR and historical feature recurrence oracle.
 for(std::size_t i=0;i<n;++i){auto dry=i<128?std::array<float,2>{}:x[i-128];std::array<float,2> wet{.9f*dry[0]+.1f*previous[0],.9f*dry[1]+.1f*previous[1]};previous=dry;
  std::array<double,13> f{};f[0]=1;for(int c=0;c<2;++c){const auto v=c?wet:dry;double p=(double(v[0])*v[0]+double(v[1])*v[1])*.5;std::array<double,4> q{};for(int k=0;k<4;++k){e[c][k]=(1-a[k])*e[c][k]+a[k]*p;q[k]=10*std::log10(std::max(1e-12,e[c][k]));}int j=1+c*5;f[j]=std::clamp((q[1]+30)/20,-4.,3.);f[j+1]=std::clamp((q[0]-q[1])/12,-3.,3.);f[j+2]=std::clamp((q[1]-q[2])/12,-3.,3.);f[j+3]=std::clamp((q[2]-q[3])/12,-3.,3.);f[j+4]=std::clamp((q[1]+50)/15,-4.,0.);}
  f[11]=f[1]*f[1];f[12]=f[6]*f[6];double d=0;for(int k=0;k<13;++k)d+=s.finish.weights[k]*f[k];const double coeff=-std::expm1(-1000/(44100.*12));db=(1-coeff)*db+coeff*std::clamp(.5*d,-12.,12.);for(auto& v:wet)v=float(v*std::pow(10.,db/20));const auto a0=wet;wet[0]-=.1f*last[0];wet[1]-=.1f*last[1];last=a0;
  const double mid=(double(wet[0])+wet[1])*.5,side=(double(wet[0])-wet[1])*.5*std::pow(10.,.1);float wl=float(mid+side),wr=float(mid-side);wl=float(.7*std::tanh(wl/.7));wr=float(.7*std::tanh(wr/.7));wl=float(wl*std::pow(10.,-.1));wr=float(wr*std::pow(10.,-.1));float l=x[i][0],r=x[i][1];forbid=true;m.process(l,r);forbid=false;err=std::max({err,std::abs(double(l-wl)),std::abs(double(r-wr))});assert(std::abs(l-wl)<2e-6&&std::abs(r-wr)<2e-6);out[i]={l,r};
 }
 std::printf("frozen two-stage finish and aligned dry feature oracle max %.9g\n",err);
 s.finish.limitDb=-3;s.finish.outputDb=6;
 for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){assert(m.prepare(rate,s));assert(m.latency()==int(std::lround(128*rate/44100)));for(int pass=0;pass<2;++pass){m.reset();forbid=true;for(std::size_t i=0;i<n;++i){float l=x[i][0],r=x[i][1];if(i==19)l=std::numeric_limits<float>::infinity();m.process(l,r);assert(std::isfinite(l)&&std::isfinite(r));assert(std::max(std::abs(l),std::abs(r))<=std::pow(10.,-.15)+1e-7);if(pass)assert(l==out[i][0]&&r==out[i][1]);else out[i]={l,r};}forbid=false;}std::printf("%.0f Hz finish reset, sample ceiling, allocation and PDC PASS\n",rate);}
 auto bad=s;bad.finish.weights[0]=31;assert(!m.prepare(44100,bad));bad=s;bad.finish.preEq.assign(514,.01f);assert(!m.prepare(44100,bad));bad=s;bad.finish.postEq[0]=std::numeric_limits<float>::quiet_NaN();assert(!m.prepare(44100,bad));std::puts("invalid finish recipes rejected");
}
