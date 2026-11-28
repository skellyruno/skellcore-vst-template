#include "PipelinedIRBank.h"
#include "VectorStereoIR.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <algorithm>
#include <ctime>
using namespace skellcore::experimental::convolution;
static unsigned allocations=0;
#if defined(__GNUC__) || defined(__clang__)
#define SKELL_TEST_NOINLINE __attribute__((noinline))
#elif defined(_MSC_VER)
#define SKELL_TEST_NOINLINE __declspec(noinline)
#else
#define SKELL_TEST_NOINLINE
#endif
SKELL_TEST_NOINLINE void* operator new(std::size_t n){++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
SKELL_TEST_NOINLINE void operator delete(void* p) noexcept {std::free(p);}
SKELL_TEST_NOINLINE void operator delete(void* p,std::size_t) noexcept {std::free(p);}
static double cpuTime(){timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)!=0)std::abort();return double(t.tv_sec)+double(t.tv_nsec)*1.e-9;}
template<class Bank> void bench(unsigned rate,unsigned buf,unsigned seconds){
    
    for(unsigned fs:{44100u,48000u,96000u,192000u})for(unsigned block:{64u,512u})for(unsigned sec:{1u,3u}){
        if(fs!=rate||block!=buf||sec!=seconds)continue;
        std::mt19937 rng(734);std::uniform_real_distribution<double> u(-1.,1.);
        std::vector<Impulse> irs(2,Impulse(fs*sec));
        for(unsigned k=0;k<irs.size();++k)for(unsigned i=0;i<irs[k].size();++i){const double gain=.003*std::exp(-6.*i/double(fs*sec));for(auto& v:irs[k][i])v=gain*u(rng);}
        Bank e;e.prepare(irs,fs,20);std::array<IRFrame,512> x{},y{};for(auto& v:x)v={.5*u(rng),.5*u(rng)};
        const unsigned n=fs*(sec+2);unsigned calls=0,miss=0;double sum=0.,worst=0.,peak=0.;std::vector<double> wall((n+block-1)/block),cpu(wall.size());unsigned cpuMiss=0;double cpuTotal=0.;const auto before=allocations;
        for(unsigned pos=0;pos<n;pos+=block){const unsigned m=std::min(block,n-pos);if(pos>=fs/4&&e.requested()==0)assert(e.request(1));auto start=std::chrono::steady_clock::now();const double cstart=cpuTime();e.process(x.data(),y.data(),m);const double ct=cpuTime()-cstart;const double t=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();wall[calls]=t;cpu[calls]=ct;cpuTotal+=ct;cpuMiss+=ct>double(m)/fs;sum+=t;worst=std::max(worst,t);miss+=t>double(m)/fs;++calls;for(unsigned j=0;j<m;++j)for(auto v:y[j]){assert(std::isfinite(v));peak=std::max(peak,std::abs(v));}}
        assert(allocations==before);assert(e.active()==1&&!e.busy());std::sort(wall.begin(),wall.end());std::sort(cpu.begin(),cpu.end());
        const auto quant=[](const auto& v,double q){return v[std::size_t(q*(v.size()-1))]*1.e6;};
        std::printf("%u,%u,%u,%u,%u,%u,%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%u,%d\n",fs,block,sec,n,calls,miss,cpuMiss,worst*1e6,sum,cpuTotal,quant(wall,.99),quant(cpu,.99),quant(cpu,.999),peak,allocations-before,!e.busy());std::fflush(stdout);
    }
}

int main(int argc,char**argv){if(argc!=5)return 2;auto fs=unsigned(std::atoi(argv[1])),b=unsigned(std::atoi(argv[2])),s=unsigned(std::atoi(argv[3])),mode=unsigned(std::atoi(argv[4]));switch(mode){case 0:bench<PipelinedIRBank>(fs,b,s);break;case 1:bench<PreparedIRBankT<VectorStereoIR<64,false>>>(fs,b,s);break;case 2:bench<PreparedIRBankT<VectorStereoIR<64,true>>>(fs,b,s);break;default:return 2;}}
