#pragma once
#include "HistoricalMatrixIR.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <vector>
namespace skellcore::matched {
// Frozen R144 finishing control model. EQ coefficients are prepared on the
// control thread; the causal replacement of centered EQ is explicit in v2.
struct HistoricalFinishSettings {
    bool enabled=false,postEnabled=false;
    std::vector<float> preEq,postEq;
    std::array<double,13> weights{};
    double strength=0,sideDb=0,clip=0,outputDb=0,limitDb=0,releaseMs=25;
};
inline bool validHistoricalFinish(const HistoricalFinishSettings& s) noexcept {
    if(!s.enabled)return true;
    auto range=[](double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;};
    auto ir=[&](const std::vector<float>& h){if(h.size()>513)return false;double total=0;for(float v:h){if(!range(v,-8,8))return false;total+=std::abs(double(v));}return total<=8;};
    if(!ir(s.preEq)||!ir(s.postEq)||!range(s.strength,0,1)||!range(s.sideDb,-24,24)||!range(s.clip,0,8)||!range(s.outputDb,-48,18)||!(s.limitDb==0||range(s.limitDb,-24,-1))||!range(s.releaseMs,5,150))return false;
    for(double w:s.weights)if(!range(w,-30,30))return false;
    return true;
}
class HistoricalFinish {
    HistoricalMatrixIR<64> pre,post;
    HistoricalFinishSettings s;
    std::vector<std::array<float,2>> delay;
    std::size_t pos=0;
    std::array<std::array<double,4>,2> energy{};
    std::array<double,4> poles{};
    double smooth=0,db=0,side=1,out=1,limit=0,release=0,guard=1;
    static void prepareEq(HistoricalMatrixIR<64>& e,const std::vector<float>& ir){std::array<std::vector<float>,12> h;h[0]=ir;h[3]=ir;e.prepare(h,2);}
    static void eq(HistoricalMatrixIR<64>& e,float& l,float& r) noexcept {const auto y=e.process({l,r,0,0,0,0});l=y[0];r=y[1];}
public:
    bool prepare(double rate,int pdc,const HistoricalFinishSettings& cfg,const std::vector<float>& preIR,const std::vector<float>& postIR){
        if(!validHistoricalFinish(cfg)||!std::isfinite(rate)||rate<32000||rate>192000||pdc<0||pdc>558)return false;
        s=cfg;delay.assign(cfg.postEnabled?std::size_t(pdc):0,{});
        if(s.enabled){prepareEq(pre,preIR);if(s.postEnabled)prepareEq(post,postIR);}
        constexpr double ms[]{3,25,100,400};for(int i=0;i<4;++i)poles[i]=-std::expm1(-1000/(rate*ms[i]));smooth=-std::expm1(-1000/(12*rate));
        side=std::pow(10.,s.sideDb/20);out=std::pow(10.,s.outputDb/20);limit=s.limitDb==0?0:std::pow(10.,s.limitDb/20);release=-std::expm1(-1000/(rate*s.releaseMs));reset();return true;
    }
    void reset() noexcept {energy={};pos=0;db=0;guard=1;std::fill(delay.begin(),delay.end(),std::array<float,2>{});if(s.enabled){pre.reset();if(s.postEnabled)post.reset();}}
    void first(float& l,float& r) noexcept {if(s.enabled&&!s.preEq.empty())eq(pre,l,r);}
    void second(float dryL,float dryR,float& l,float& r) noexcept {
        if(!s.enabled||!s.postEnabled)return;
        if(!delay.empty()){const auto v=delay[pos];delay[pos]={dryL,dryR};if(++pos==delay.size())pos=0;dryL=v[0];dryR=v[1];}
        if(s.strength>0){
            std::array<double,13> f{};f[0]=1;
            const double p[2]{(double(dryL)*dryL+double(dryR)*dryR)*.5,(double(l)*l+double(r)*r)*.5};
            for(int c=0;c<2;++c){std::array<double,4> level{};for(int k=0;k<4;++k){auto& e=energy[c][k];e+=poles[k]*(p[c]-e);if(e<1e-30)e=0;level[k]=10*std::log10(std::max(e,1e-12));}const int j=1+c*5;
                f[j]=std::clamp((level[1]+30)/20,-4.,3.);f[j+1]=std::clamp((level[0]-level[1])/12,-3.,3.);f[j+2]=std::clamp((level[1]-level[2])/12,-3.,3.);f[j+3]=std::clamp((level[2]-level[3])/12,-3.,3.);f[j+4]=std::clamp((level[1]+50)/15,-4.,0.);}
            f[11]=f[1]*f[1];f[12]=f[6]*f[6];double target=0;for(int k=0;k<13;++k)target+=s.weights[k]*f[k];db+=smooth*(std::clamp(target*s.strength,-12.,12.)-db);
            const double gain=std::pow(10.,db/20);l=float(l*gain);r=float(r*gain);
        }
        if(!s.postEq.empty())eq(post,l,r);
        const double m=(double(l)+r)*.5,z=(double(l)-r)*.5*side;l=float(m+z);r=float(m-z);
        if(s.clip>0){l=float(s.clip*std::tanh(l/s.clip));r=float(s.clip*std::tanh(r/s.clip));}
        l=float(l*out);r=float(r*out);
        if(limit>0){const double peak=std::max(std::abs(double(l)),std::abs(double(r)));const double target=peak>limit?limit/peak:1.;guard=target<guard?target:std::min(target,guard+release*(1-guard));l=float(l*guard);r=float(r*guard);}
        if(!std::isfinite(l)||!std::isfinite(r))l=r=0;
    }
};
}
