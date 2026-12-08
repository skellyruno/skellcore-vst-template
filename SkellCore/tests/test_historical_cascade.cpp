#ifdef NDEBUG
#undef NDEBUG
#endif
#include "HistoricalCascade.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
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
using Stereo=std::array<float,2>;
static HistoricalCascadeSettings graph(){
    HistoricalCascadeSettings s;s.root.kind=0;s.root.lead=128;s.root.taps.resize(129*4);s.root.taps[512]=s.root.taps[513]=s.root.taps[514]=1;s.root.taps[515]=-1;
    HistoricalNodeSettings correction;correction.kind=HistoricalNodeKind::correction;correction.correction.enabled=correction.correction.postEnabled=true;correction.correction.postEq={.9f,.1f};correction.correction.strength=.5;correction.correction.weights[1]=1.;s.nodes.push_back(correction);
    HistoricalNodeSettings curve;curve.kind=HistoricalNodeKind::curve;curve.knots={-90,-30,0};curve.values={-2,1,-1};curve.eq[1]=.7;curve.threshold=.2;curve.ratio=2;s.nodes.push_back(curve);
    HistoricalNodeSettings env;env.kind=HistoricalNodeKind::envelope;env.a=2;env.weights[0]=1;env.weights[7]=-2;env.strength=.5;env.slope=-.1;env.threshold=.25;env.eq[3]=-.7;s.nodes.push_back(env);
    HistoricalNodeSettings blend;blend.kind=HistoricalNodeKind::blend;blend.a=1;blend.b=3;blend.mix=.65;blend.guard=.75;blend.threshold=.25;s.nodes.push_back(blend);
    HistoricalNodeSettings preserve;preserve.kind=HistoricalNodeKind::preserve;preserve.a=4;preserve.b=3;preserve.mix=.4;preserve.guard=.6;preserve.threshold=.2;preserve.alignDb=1;preserve.expansion=.15;s.nodes.push_back(preserve);
    HistoricalNodeSettings gain;gain.a=5;gain.trimDb=3;gain.limitDb=-2;s.nodes.push_back(gain);return s;
}
int main(){
    auto s=graph();assert(validHistoricalCascade(s));
    std::vector<Stereo> in(24000),out(in.size());for(std::size_t i=0;i<in.size();++i)in[i]={float(.31*std::sin(i*.071)+.1*std::cos(i*.31)),float(.22*std::cos(i*.127))};
    auto model=std::make_unique<HistoricalCascade>();
    for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){
        assert(model->prepare(rate,s));int lat=int(std::lround(128*rate/44100));assert(model->latency()==lat&&lat*1000<rate*3);
        for(int pass=0;pass<2;++pass){model->reset();forbid=true;for(std::size_t i=0;i<in.size();++i){auto v=in[i];if(i==300)v[1]=std::numeric_limits<float>::infinity();model->process(v[0],v[1]);assert(std::isfinite(v[0])&&std::isfinite(v[1]));if(i<std::size_t(lat))assert(v==Stereo{});assert(std::max(std::abs(v[0]),std::abs(v[1]))<=std::pow(10.,-.1)+1e-7);if(pass)assert(v==out[i]);else out[i]=v;}forbid=false;}
        model->reset();forbid=true;for(std::size_t i=0;i<in.size()/2;++i){auto v=in[i];if(i==300)v[1]=std::numeric_limits<float>::infinity();model->process(v[0],v[1]);assert(v==out[i]);}forbid=false;
        std::printf("%.0f Hz serial/parallel, PDC, allocation, finite, ceiling, reset and causal prefix PASS\n",rate);
    }
    auto bad=s;bad.nodes[0].a=1;assert(!model->prepare(44100,bad));bad=s;bad.nodes[3].b=99;assert(!model->prepare(44100,bad));bad=s;bad.nodes.resize(13);assert(!model->prepare(44100,bad));bad=s;bad.nodes[1].knots[1]=-91;assert(!model->prepare(44100,bad));bad=s;bad.nodes[2].weights[0]=std::numeric_limits<double>::quiet_NaN();assert(!model->prepare(44100,bad));bad=s;bad.nodes[4].threshold=0;assert(!model->prepare(44100,bad));bad=s;bad.nodes[5].limitDb=-.5;assert(!model->prepare(44100,bad));
    // Algebraic branch oracle: root identity, parallel gain 0.5, constant
    // blend 0.25, then gain 2; exact expected result 1.75*root.
    HistoricalCascadeSettings a;a.root=s.root;a.root.lead=0;a.root.taps={1,1,1,-1};HistoricalNodeSettings g;g.trimDb=20*std::log10(.5);a.nodes.push_back(g);HistoricalNodeSettings b;b.kind=HistoricalNodeKind::blend;b.a=0;b.b=1;b.mix=.25;b.threshold=1;a.nodes.push_back(b);g.a=2;g.trimDb=20*std::log10(2.);a.nodes.push_back(g);assert(model->prepare(44100,a));forbid=true;for(auto x:in){auto y=x;model->process(y[0],y[1]);assert(std::abs(y[0]-1.75*x[0])<2e-7&&std::abs(y[1]-1.75*x[1])<2e-7);}forbid=false;
    std::puts("Invalid graph rejection and analytic branch oracle PASS");
}
