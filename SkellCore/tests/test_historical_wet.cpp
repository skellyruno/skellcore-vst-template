#ifdef NDEBUG
#undef NDEBUG
#endif
#include "HistoricalCascade.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#if defined(_MSC_VER)
#define TEST_NOINLINE __declspec(noinline)
#else
#define TEST_NOINLINE __attribute__((noinline))
#endif
static bool forbid=false;
TEST_NOINLINE void* operator new(std::size_t n){if(forbid)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
TEST_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
TEST_NOINLINE void operator delete(void*p)noexcept{std::free(p);}
TEST_NOINLINE void operator delete[](void*p)noexcept{std::free(p);}
TEST_NOINLINE void operator delete(void*p,std::size_t)noexcept{std::free(p);}
TEST_NOINLINE void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
using namespace skellcore::matched;
using Stereo=std::array<float,2>;
static HistoricalModelSettings identity(int lead){HistoricalModelSettings s;s.lead=lead;s.taps.resize(std::size_t(lead+1)*4);const auto k=std::size_t(lead)*4;s.taps[k]=s.taps[k+1]=s.taps[k+2]=1;s.taps[k+3]=-1;return s;}
struct ClockMod:HistoricalWetModulation {
    int clock=0;
    bool prepare(int,const std::array<int,8>&)override{return true;}
    void reset()noexcept override{clock=0;}
    void process(float* l,float* r,int n)noexcept override{for(int i=0;i<n;++i){const float gain=float((clock++%7)+1)/8;l[i]*=gain;r[i]*=gain;}}
};
struct FastClockMod final:ClockMod {
    int fastCalls=0;
    void resetWithSilentPreroll(int frames)noexcept override{reset();clock=frames;++fastCalls;}
};
int main(){
    HistoricalCascadeSettings s;s.root=identity(64);s.wet.enabled=true;s.wet.legacy=false;s.wet.serial=identity(64);
    s.wet.echo.count=2;s.wet.echo.lags={0,16,0,0,0,0};s.wet.echo.matrix[0]={1,0};s.wet.echo.matrix[1]={0,1};s.wet.echo.matrix[4]={.25,0};s.wet.echo.matrix[5]={0,.25};s.nodes.resize(1);
    auto c=std::make_unique<HistoricalCascade>();assert(c->prepare(44100,s)&&c->latency()==128);
    // Independently calculable two serial leads + feed-forward echo.
    forbid=true;for(int i=0;i<256;++i){float l=i==0?.25f:0,r=i==0?-.125f:0;c->process(l,r);const float expected=i==128?1.f:i==144?.25f:0.f;assert(std::abs(l-.25f*expected)<1e-6&&std::abs(r+.125f*expected)<1e-6);}forbid=false;
    std::vector<Stereo> input(16384),out(input.size());for(std::size_t i=0;i<input.size();++i)input[i]={float(.12*std::sin(i*.07)),float(.1*std::cos(i*.1))};
    for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){
        assert(c->prepare(rate,s));assert(c->latency()==2*int(std::lround(64*rate/44100.)));
        for(int pass=0;pass<2;++pass){c->reset();forbid=true;for(std::size_t i=0;i<input.size();++i){auto v=input[i];c->process(v[0],v[1]);assert(std::isfinite(v[0])&&std::isfinite(v[1]));if(pass)assert(v==out[i]);else out[i]=v;}forbid=false;}
        auto m=s;m.wet.echo={};m.wet.serial={};m.wet.modulation=true;m.wet.raw[0]=1;m.wet.wetMix=.5;m.wet.prerollFrames=88200;
        auto mock=std::make_unique<ClockMod>();auto* clock=mock.get();c->setModulation(std::move(mock));assert(c->prepare(rate,m));const auto expectedClock=int(std::lround(88200*rate/44100.));assert(clock->clock==expectedClock&&c->latency()==int(std::lround(64*rate/44100.)));
        for(int pass=0;pass<2;++pass){forbid=true;c->reset();assert(clock->clock==expectedClock);for(std::size_t i=0;i<input.size();++i){auto v=input[i];c->process(v[0],v[1]);assert(std::isfinite(v[0])&&std::isfinite(v[1]));if(pass)assert(v==out[i]);else out[i]=v;}forbid=false;assert(clock->clock==expectedClock+int(input.size())-c->latency());}
        auto fast=std::make_unique<FastClockMod>();auto* fastClock=fast.get();
        c->setModulation(std::move(fast));assert(c->prepare(rate,m)&&fastClock->fastCalls==1);
        forbid=true;c->reset();assert(fastClock->fastCalls==2&&fastClock->clock==expectedClock);
        for(std::size_t i=0;i<input.size();++i){auto v=input[i];c->process(v[0],v[1]);assert(v==out[i]);}
        forbid=false;
        std::printf("%.0f Hz: serial lead, echo, clock warmup/fast dispatch, reset, finite, allocation PASS\n",rate);
    }
    auto bad=s;bad.root=identity(128);assert(!c->prepare(44100,bad));bad=s;bad.wet.echo.lags[1]=0;assert(!c->prepare(44100,bad));bad=s;bad.wet.serial.taps[0]=std::numeric_limits<float>::quiet_NaN();assert(!c->prepare(44100,bad));bad=s;bad.wet.modulation=true;assert(!c->prepare(44100,bad));
    // R185 dry-keyed echo return and post-modulation order, with a known mock clock.
    HistoricalCascadeSettings a;a.root=identity(0);a.nodes.resize(1);
    auto& tail=a.nodes[0];tail.kind=HistoricalNodeKind::echoTail;tail.echo.count=2;tail.echo.lags={0,16,0,0,0,0};tail.echo.matrix[4]={.25,0};tail.echo.matrix[5]={0,.25};
    a.postWet.enabled=true;a.postWet.legacy=false;a.postWet.modulation=true;a.postWet.raw[0]=1;a.postWet.wetMix=1;
    c->setPostModulation(std::make_unique<ClockMod>());assert(c->prepare(44100,a)&&c->latency()==0);
    for(int pass=0;pass<2;++pass){c->reset();forbid=true;for(int i=0;i<40;++i){float l=i==0?.25f:0,r=i==0?-.125f:0;c->process(l,r);const float source=i==0?1.f:i==16?.25f:0.f;const float g=float(i%7+1)/8;assert(std::abs(l-.25f*source*g)<1e-7&&std::abs(r+.125f*source*g)<1e-7);}forbid=false;}
    auto invalid=a;invalid.nodes[0].echo.matrix[0][0]=.1;assert(!c->prepare(44100,invalid));
    invalid=a;invalid.postWet.echo.count=1;assert(!c->prepare(44100,invalid));
    std::puts("Independent serial/echo impulse oracle and invalid graph rejection PASS");
}
