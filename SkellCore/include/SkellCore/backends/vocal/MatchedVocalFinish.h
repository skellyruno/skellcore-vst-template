#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace skellcore::matched {
// Optional causal three-band finish. Complementary bands sum to the original
// signal at unity. Shared stereo detector preserves balance and phase; no
// allocations or lookahead. Settings are frozen with the native recipe.
struct VocalFinishSettings {
    bool enabled=false;
    std::array<double,2> crossover{{350,3200}};
    std::array<double,3> midDb{},sideDb{},slope{},threshold{{-30,-30,-30}};
    double attackMs=3,releaseMs=85;
};
inline bool validFinish(const VocalFinishSettings& s,double rate) noexcept {
    auto bounded=[](double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;};
    if(!s.enabled)return true;
    if(!bounded(rate,32000,192000)||!bounded(s.crossover[0],80,1200)||!bounded(s.crossover[1],1500,8000)||!bounded(s.attackMs,.3,100)||!bounded(s.releaseMs,5,500))return false;
    for(int k=0;k<3;++k)if(!bounded(s.midDb[k],-12,12)||!bounded(s.sideDb[k],-24,18)||!bounded(s.slope[k],-.8,.8)||!bounded(s.threshold[k],-70,0))return false;
    return true;
}
class VocalFinish {
    VocalFinishSettings s;
    std::array<double,2> alpha{},midLow{},sideLow{};
    std::array<double,3> midGain{},sideGain{},power{},gain{},target{};
    double attack=0,release=0,smooth=0;
    int phase=0;
public:
    bool prepare(double rate,const VocalFinishSettings& settings) noexcept {
        if(!validFinish(settings,rate))return false;
        s=settings;
        if(s.enabled){
            for(int k=0;k<2;++k)alpha[k]=-std::expm1(-6.2831853071795864769*s.crossover[k]/rate);
            attack=-std::expm1(-1/(rate*s.attackMs*.001));release=-std::expm1(-1/(rate*s.releaseMs*.001));
            smooth=-std::expm1(-1/(rate*.003));
            for(int k=0;k<3;++k){midGain[k]=std::pow(10.,s.midDb[k]/20);sideGain[k]=std::pow(10.,s.sideDb[k]/20);}
        }
        reset();return true;
    }
    void reset() noexcept {midLow={};sideLow={};power={};gain={1,1,1};target={1,1,1};phase=0;}
    void process(float& l,float& r) noexcept {
        if(!s.enabled)return;
        if(!std::isfinite(l))l=0;
        if(!std::isfinite(r))r=0;
        const double m=(double(l)+r)*.5,z=(double(l)-r)*.5;
        for(int k=0;k<2;++k){midLow[k]+=alpha[k]*(m-midLow[k]);sideLow[k]+=alpha[k]*(z-sideLow[k]);if(std::abs(midLow[k])<1e-30)midLow[k]=0;if(std::abs(sideLow[k])<1e-30)sideLow[k]=0;}
        const std::array<double,3> mb{{midLow[0],midLow[1]-midLow[0],m-midLow[1]}},sb{{sideLow[0],sideLow[1]-sideLow[0],z-sideLow[1]}};
        double om=m,os=z;
        for(int k=0;k<3;++k){
            const double p=mb[k]*mb[k]+sb[k]*sb[k];power[k]+=(p>power[k]?attack:release)*(p-power[k]);
            if(power[k]<1e-30)power[k]=0;
            if(phase==0){const double db=10*std::log10(std::max(power[k],1e-14));target[k]=std::pow(10.,std::clamp(s.slope[k]*std::max(0.,db-s.threshold[k]),-12.,12.)/20);}
            gain[k]+=smooth*(target[k]-gain[k]);
            om+=mb[k]*(midGain[k]*gain[k]-1);os+=sb[k]*(sideGain[k]*gain[k]-1);
        }
        phase=(phase+1)&15;l=float(om+os);r=float(om-os);
    }
};
}
