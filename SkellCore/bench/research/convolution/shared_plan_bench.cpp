#include "VectorStereoIR.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <ctime>
#include <sys/resource.h>
using namespace skellcore::experimental::convolution;
static double cpu(){timespec t{};if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)!=0)std::abort();return double(t.tv_sec)+1e-9*t.tv_nsec;}
template<unsigned G,bool SSE> int run(unsigned fs,unsigned block,unsigned count,unsigned mode){
    using E=VectorStereoIR<G,true,SSE>;using F=typename E::Frame;using T=typename E::Tap;
    std::mt19937 rng(812);std::uniform_real_distribution<double> u(-1.,1.);std::vector<T> ir(3*fs);for(unsigned i=0;i<ir.size();++i)for(auto& v:ir[i])v=.003*std::exp(-6.*i/ir.size())*u(rng);
    const auto start=cpu();auto plan=E::preparePlan(ir);const auto bytes=plan->immutableBytes();std::vector<std::unique_ptr<E>> engines;
    for(unsigned k=0;k<count;++k)engines.emplace_back(std::make_unique<E>(mode?plan:(k?E::preparePlan(ir):plan),mode==2?k*4051u:0));
    double prepare=cpu()-start;plan.reset();std::vector<F> x(block),y(block);for(auto& v:x)v={.5*u(rng),.5*u(rng)};
    const unsigned n=fs*5;std::vector<double> times;times.reserve((n+block-1)/block);double total=0,peak=0;unsigned misses=0,wallMiss=0;
    for(unsigned pos=0;pos<n;pos+=block){const auto len=std::min(block,n-pos);auto w=std::chrono::steady_clock::now();const double c=cpu();for(auto& e:engines)e->process(x.data(),y.data(),len);const double t=cpu()-c;const double dt=std::chrono::duration<double>(std::chrono::steady_clock::now()-w).count();times.push_back(t);total+=t;misses+=t>double(len)/fs;wallMiss+=dt>double(len)/fs;for(unsigned j=0;j<len;++j)for(double v:y[j]){if(!std::isfinite(v))return 3;peak=std::max(peak,std::abs(v));}}
    std::sort(times.begin(),times.end());rusage r{};getrusage(RUSAGE_SELF,&r);std::printf("%u,%u,%u,%u,%u,%u,%zu,%u,%u,%.9g,%.9g,%.9g,%zu,%ld,%.9g\n",fs,block,count,mode,G,unsigned(SSE),times.size(),misses,wallMiss,total,times[std::size_t(.99*(times.size()-1))]*1e6,prepare,bytes*(mode?1:count),r.ru_maxrss,peak);return 0;
}
int main(int argc,char** argv){if(argc!=7)return 2;const auto fs=unsigned(std::atoi(argv[1])),block=unsigned(std::atoi(argv[2])),n=unsigned(std::atoi(argv[3])),mode=unsigned(std::atoi(argv[4])),g=unsigned(std::atoi(argv[5])),sse=unsigned(std::atoi(argv[6]));if((fs!=96000&&fs!=192000&&fs!=48000)||!block||block>1024||!n||n>4||mode>2)return 2;if(g==16)return sse?run<16,true>(fs,block,n,mode):run<16,false>(fs,block,n,mode);if(g==32)return sse?run<32,true>(fs,block,n,mode):run<32,false>(fs,block,n,mode);return sse?run<64,true>(fs,block,n,mode):run<64,false>(fs,block,n,mode);}
