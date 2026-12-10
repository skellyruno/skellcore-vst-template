#ifdef NDEBUG
#undef NDEBUG
#endif
#include "HistoricalMatrixIR.h"
#include "MatchedHistoricalModel.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <limits>
static bool forbid=false;
void* operator new(std::size_t n){if(forbid)std::abort();if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
using namespace skellcore::matched;
template<std::size_t P> void check(){
    HistoricalMatrixIR<P> ir;double worst=0;
    for(std::size_t length:{1u,127u,128u,129u,511u,512u,513u,1024u,1025u,4097u}){
        std::array<std::vector<float>,12> h;
        for(std::size_t k=0;k<12;++k){if(k==3||k==8)continue;h[k].resize(length);for(std::size_t j=0;j<length;++j)if(j==0||j==length-1||j==P||j==2*P)h[k][j]=float(.1*std::sin((j+1)*(k+1)));}
        // Force a long leading-zero partition and asymmetric path lengths.
        if(length>2*P){std::fill_n(h[0].begin(),2*P,0.f);h[5].resize(P+1);}
        ir.prepare(h,6,length%2==0?P/3:0);const std::size_t n=length+2*P+17;
        std::vector<std::array<float,6>> x(n);std::vector<std::array<float,2>> out(n);
        for(std::size_t i=0;i<n;++i)for(std::size_t k=0;k<6;++k)x[i][k]=float(.2*std::cos(.013*(i+1)*(k+1)));
        x[3][1]=std::numeric_limits<float>::infinity();
        // Sparse independent direct-convolution oracle.
        std::vector<std::array<double,2>> expected(n);
        for(std::size_t k=0;k<12;++k)for(std::size_t j=0;j<h[k].size();++j)if(h[k][j]!=0)for(std::size_t i=j;i<n;++i){float v=x[i-j][k/2];expected[i][k%2]+=std::isfinite(v)?double(v)*h[k][j]:0.;}
        for(int pass=0;pass<2;++pass){ir.reset();forbid=true;for(std::size_t i=0;i<n;++i){const auto y=ir.process(x[i]);for(std::size_t c=0;c<2;++c){double e=std::abs(double(y[c])-expected[i][c]);worst=std::max(worst,e);assert(e<2e-6);if(pass)assert(y[c]==out[i][c]);}if(!pass)out[i]=y;}forbid=false;}
    }
    // Reprepare from active long paths to silent bank; no stale spectra.
    std::array<std::vector<float>,12> zero;ir.prepare(zero,2);forbid=true;for(std::size_t i=0;i<3*P;++i){const auto y=ir.process({1,1,1,1,1,1});assert(y[0]==0&&y[1]==0);}forbid=false;
    std::printf("P=%zu: 10 lengths, six bases, sparse paths, reset, reprepare, nonfinite, allocation PASS max %.9g\n",P,worst);
}
template<std::size_t P> void denseDelayed(){
    // Exercise the exact late-only scheduling branch at arbitrary phase.
    std::array<std::vector<float>,12> h;
    for(std::size_t k=0;k<12;++k){h[k].resize(3*P+37);for(std::size_t j=2*P;j<h[k].size();++j)h[k][j]=float(.001*std::sin(.037*(j+1)*(k+1)));}
    constexpr std::size_t n=5*P+53;
    std::vector<std::array<float,6>> x(n);std::vector<std::array<double,2>> want(n);
    for(std::size_t i=0;i<n;++i)for(std::size_t k=0;k<6;++k)x[i][k]=float(.2*std::sin(.053*(i+1)*(k+1)));
    for(std::size_t k=0;k<12;++k)for(std::size_t j=2*P;j<h[k].size();++j)for(std::size_t i=j;i<n;++i)want[i][k%2]+=double(x[i-j][k/2])*h[k][j];
    HistoricalMatrixIR<P> ir;double worst=0;
    for(std::size_t phase:{std::size_t(0),std::size_t(1),P/3,P-1}){ir.prepare(h,6,phase);forbid=true;for(std::size_t i=0;i<n;++i){const auto y=ir.process(x[i]);for(std::size_t c=0;c<2;++c){double err=std::abs(y[c]-want[i][c]);worst=std::max(worst,err);assert(err<2e-6);}}forbid=false;}
    std::printf("P=%zu dense delayed tier, four phases, oracle and allocation PASS max %.9g\n",P,worst);
}
int main(){check<128>();check<512>();denseDelayed<128>();denseDelayed<512>();
    HistoricalModel model;HistoricalModelSettings s;s.kind=2;s.lead=128;s.taps.resize(1152*12);
    for(std::size_t k=0;k<12;++k){s.taps[128*12+k]=float(.12*std::cos(k));s.taps[1024*12+k]=float(.03*std::sin(k));}s.limitDb=-3;s.outputDb=3;s.slope=.2;
    for(double rate:{32000.,44100.,48000.,88200.,96000.,192000.}){assert(model.prepare(rate,s));assert(model.latency()==int(std::lround(128*rate/44100)));std::vector<std::array<float,2>> output(12000);
        for(int pass=0;pass<2;++pass){model.reset();forbid=true;for(std::size_t i=0;i<output.size();++i){float l=float(.5*std::sin(i*.013)),r=float(.2*std::cos(i*.023));model.process(l,r);assert(std::isfinite(l)&&std::isfinite(r)&&std::max(std::abs(l),std::abs(r))<=std::pow(10.,-.15)+1e-7);if(pass)assert(output[i][0]==l&&output[i][1]==r);else output[i]={l,r};}forbid=false;}
        std::printf("%.0f Hz: six-basis chain deterministic and bounded; PDC %d\n",rate,model.latency());}
    // Pruned path has L1 <=1e-10. A full-scale side-only impulse cannot
    // perturb the retained audible mid path by more than that bound.
    HistoricalModelSettings dust;dust.kind=0;dust.lead=0;dust.taps.assign(1025*4,0);dust.taps[0]=1;dust.taps[1]=1;dust.taps[2]=1e-12f;dust.taps[1024*4+3]=2e-12f;
    assert(model.prepare(44100,dust));forbid=true;for(int i=0;i<2048;++i){float l=i==0?1.f:0.f,r=-l;model.process(l,r);assert(l==0&&r==0);}forbid=false;
    s.lead=129;assert(!model.prepare(44100,s));
}
