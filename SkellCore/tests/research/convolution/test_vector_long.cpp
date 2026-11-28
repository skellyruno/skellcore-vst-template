#include "PipelinedIRBank.h"
#include "VectorStereoIR.h"
#include <cassert>
#include <random>
#include <iostream>
using namespace skellcore::experimental::convolution;
int main(){
    Impulse ir(300017);std::mt19937 rng(27);std::uniform_real_distribution<double> u(-.1,.1);
    const std::vector<std::size_t> offsets{0,1,63,64,511,512,4095,4096,32767,32768,262143,262144,300016};
    for(auto k:offsets)for(auto& a:ir[k])a=u(rng);
    const std::size_t n=ir.size()+18000;std::vector<IRFrame> x(n),y(n),z(n),expected(n);
    for(std::size_t i=0;i<17000;++i)if(i<2000||i>12000)x[i]={u(rng),u(rng)};
    for(std::size_t i=0;i<17000;++i)for(auto j:offsets){const auto& h=ir[j];auto& o=expected[i+j];o[0]+=x[i][0]*h[0]+x[i][1]*h[1];o[1]+=x[i][0]*h[2]+x[i][1]*h[3];}
    VectorStereoIR<64,true> a(ir);VectorStereoIR<64,false> b(ir);a.process(x.data(),y.data(),n);for(std::size_t pos=0;pos<n;){auto m=std::min<std::size_t>(127,n-pos);b.process(x.data()+pos,z.data()+pos,m);pos+=m;}
    double max=0.;for(std::size_t i=0;i<n;++i){for(unsigned c=0;c<2;++c)assert(std::abs(y[i][c]-z[i][c])<2e-12);for(unsigned c=0;c<2;++c)max=std::max(max,std::abs(y[i][c]-expected[i][c]));}assert(max<1e-12);std::cout<<n<<" frames, max error "<<max<<'\n';
    // Reuse a long bank after its exact drain; output must contain only the new excitation.
    PreparedIRBankT<VectorStereoIR<64,true>> bank;Impulse dry(1);dry[0]={1,0,0,1};bank.prepare({ir,dry},192000,1);bank.tick({.2,-.1});assert(bank.request(1));for(std::size_t i=0;i<ir.size()+VectorStereoIR<64,true>::drainFrames(ir.size())+bank.fadeFrames()+4096;++i)bank.tick({});assert(!bank.busy()&&bank.active()==1);assert(bank.request(0));for(std::size_t i=0;i<bank.fadeFrames()+4096+1;++i){auto v=bank.tick({});assert(std::abs(v[0])<1e-12&&std::abs(v[1])<1e-12);}assert(!bank.busy()&&bank.active()==0);
    auto v=bank.tick({.2,-.1});assert(std::abs(v[0]-(.2*ir[0][0]-.1*ir[0][1]))<1e-12);assert(std::abs(v[1]-(.2*ir[0][2]-.1*ir[0][3]))<1e-12);
}
