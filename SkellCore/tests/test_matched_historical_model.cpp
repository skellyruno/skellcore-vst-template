#ifdef NDEBUG
#undef NDEBUG
#endif
#include <SkellCore/backends/vocal/MatchedHistoricalModel.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
#include <chrono>
static bool trap=false;
void* operator new(std::size_t n){if(trap)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void*p)noexcept{std::free(p);}void operator delete[](void*p)noexcept{std::free(p);}void operator delete(void*p,std::size_t)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
int main(){using namespace skellcore::matched;HistoricalModelSettings s;s.kind=0;s.lead=128;s.taps.resize(16512*4);for(int k=0;k<16512;++k){s.taps[k*4]=float(std::sin(k*.1)*std::exp(-k/1600.)*.0005);s.taps[k*4+3]=s.taps[k*4];}s.taps[128*4]=1;s.taps[128*4+1]=1;s.taps[128*4+2]=1;s.taps[128*4+3]=-1;
 HistoricalModel m;assert(m.prepare(44100,s));assert(m.latency()==128);double worst=0;
 trap=true;for(int k=0;k<17000;++k){float l=k==0?.2f:0,r=k==0?.1f:0;m.process(l,r);float a=0,b=0;if(k<16512){a=.15f*s.taps[k*4]+.05f*s.taps[k*4+2];b=.15f*s.taps[k*4+1]+.05f*s.taps[k*4+3];}worst=std::max({worst,std::abs(double(l-a)),std::abs(double(r-b))});assert(std::abs(l-a)<2e-7&&std::abs(r-b)<2e-7);}trap=false;std::printf("44100 exact coefficient impulse, direct/late boundary, max error %.9g\n",worst);
 for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){assert(m.prepare(rate,s));assert(m.latency()==int(std::lround(128*rate/44100)));std::vector<std::array<float,2>> y(20000);for(int pass=0;pass<2;++pass){m.reset();trap=true;for(std::size_t k=0;k<y.size();++k){float l=k==17?std::numeric_limits<float>::infinity():float(.2*std::sin(k*.123)),r=float(.1*std::cos(k*.07));m.process(l,r);assert(std::isfinite(l)&&std::isfinite(r));if(pass)assert(l==y[k][0]&&r==y[k][1]);else y[k]={l,r};}trap=false;}std::printf("%.0f Hz PDC %d deterministic reset finite allocation pass\n",rate,m.latency());}
 auto bad=s;bad.taps[0]=std::numeric_limits<float>::quiet_NaN();assert(!m.prepare(44100,bad));bad=s;bad.lead=129;assert(!m.prepare(44100,bad));bad=s;bad.taps.pop_back();assert(!m.prepare(44100,bad));
 s.kind=1;s.taps.assign(1152*6,0);s.taps[128*6]=s.taps[128*6+1]=.5; s.taps[128*6+2]=s.taps[128*6+3]=.2;assert(m.prepare(44100,s));std::vector<float> history(128);double e3=0,e90=0;for(int i=0;i<30000;++i){float v=float(.17*std::sin(i*.075)),l=v,r=v;e3+=-std::expm1(-1000/(44100.*3))*(double(v)*v-e3);e90+=-std::expm1(-1000/(44100.*90))*(double(v)*v-e90);const double g=std::clamp(std::sqrt(std::max({e3,e90,1e-12}))/.063,.03,30.);float expected=i<128?0:history[std::size_t(i%128)];history[std::size_t(i%128)]=float(.5*v+.2*v*(std::clamp(std::pow(g,-.5),.2,4.)-1));m.process(l,r);assert(std::abs(l-expected)<2e-7&&std::abs(r-expected)<2e-7);}std::puts("nonlinear basis with lead 128 passes");
 s.limitDb=-3;s.releaseMs=15;s.outputDb=12;assert(m.prepare(44100,s));assert(m.latency()==128);trap=true;for(int i=0;i<30000;++i){float l=.8f*std::sin(i*.075f),r=.6f*std::cos(i*.035f);m.process(l,r);assert(std::abs(l)<=std::pow(10.,-3./20)+1e-7&&std::abs(r)<=std::pow(10.,-3./20)+1e-7);}trap=false;s.limitDb=-.5;assert(!m.prepare(44100,s));std::puts("zero-lookahead linked sample ceiling pass");
}
