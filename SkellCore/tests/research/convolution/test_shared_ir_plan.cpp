#include "VectorStereoIR.h"
#include <cassert>
#include <iostream>
#include <random>
using namespace skellcore::experimental::convolution;
int main(){
    using E=VectorStereoIR<64,true>;using S=VectorStereoIR<64,true,true>;using Scalar=VectorStereoIR<64,false>;
    using Frame=E::Frame;using Tap=E::Tap;
    std::vector<Tap> ir(300017);std::mt19937 rng(382);std::uniform_real_distribution<double> u(-.1,.1);
    const std::array<std::size_t,13> offsets{0,1,63,64,511,512,4095,4096,32767,32768,262143,262144,300016};
    for(auto i:offsets)for(auto& v:ir[i])v=u(rng);
    const auto plan=E::preparePlan(ir);E a(plan),b(plan),c(plan,4317);S s(ir);Scalar scalar(ir);
    const std::size_t n=ir.size()+5000;std::vector<Frame> x(n),y(n),z(n),w(n),v(n),q(n),expected(n);
    for(std::size_t i=0;i<4096;++i){x[i]={u(rng),u(rng)};for(auto j:offsets){const auto& h=ir[j];auto& o=expected[i+j];o[0]+=x[i][0]*h[0]+x[i][1]*h[1];o[1]+=x[i][0]*h[2]+x[i][1]*h[3];}}
    a.process(x.data(),y.data(),n);c.process(x.data(),w.data(),n);s.process(x.data(),v.data(),n);scalar.process(x.data(),q.data(),n);
    for(std::size_t pos=0;pos<n;){const auto len=std::min<std::size_t>(127,n-pos);b.process(x.data()+pos,z.data()+pos,len);pos+=len;}
    double cross=0,oracle=0;
    for(std::size_t i=0;i<n;++i){assert(y[i]==z[i]);for(unsigned j=0;j<2;++j){for(double r:{y[i][j],w[i][j],v[i][j],q[i][j]}){oracle=std::max(oracle,std::abs(r-expected[i][j]));cross=std::max(cross,std::abs(r-y[i][j]));}}}
    assert(oracle<2e-12&&cross<2e-12);
    std::cout<<"shared bytes "<<plan->immutableBytes()<<", same-backend exact parity; cross max "<<cross<<", oracle max "<<oracle<<'\n';
    // One silent instance must never receive another instance's state.
    E silent(plan,97);for(unsigned i=0;i<4096;++i){a.tick({.1,-.1});assert((silent.tick({})==Frame{}));}
}
