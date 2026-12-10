#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
namespace skellcore::matched {
// Source-only, complementary four-band adaptive M/S transfer. Three causal
// detector time scales; gain targets updated at 1 ms, smoothed per sample.
// Frozen coefficients are per-preset controls, never reference samples.
struct AdaptiveTransferSettings {
    bool enabled=false;
    std::array<double,3> crossover{{250,1800,6000}};
    std::array<std::array<double,8>,8> weights{}; // band*2 + mid/side
    double strength=0,limitDb=9,smoothMs=5;
};
inline bool validAdaptiveTransfer(const AdaptiveTransferSettings& s,double rate) noexcept {
    if(!s.enabled)return true;
    auto range=[](double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;};
    if(!range(rate,32000,192000)||!range(s.crossover[0],80,700)||!range(s.crossover[1],900,3500)||!range(s.crossover[2],4000,10000)||!range(s.strength,0,1)||!range(s.limitDb,0,12)||!range(s.smoothMs,1,30))return false;
    for(const auto& row:s.weights)for(double v:row)if(!range(v,-24,24))return false;
    return true;
}
class AdaptiveTransfer {
    using Triple=std::array<double,3>;
    AdaptiveTransferSettings s;
    std::array<Triple,2> low{};
    std::array<Triple,9> energy{}; // global mid + eight band detectors
    std::array<double,3> filter{},detector{};
    std::array<double,8> current{},target{};
    int hop=1,phase=0;
    double smoothing=0;
    bool active=false;
    static double level(double p) noexcept {return 10*std::log10(std::max(p,1e-12));}
    static double feature(double x) noexcept {return std::clamp(x,-3.,3.);}
    void update(std::size_t index,double x) noexcept {
        const double p=x*x;
        for(std::size_t k=0;k<3;++k){auto& e=energy[index][k];e+=detector[k]*(p-e);if(e<1e-30)e=0;}
    }
public:
    bool prepare(double rate,const AdaptiveTransferSettings& cfg) noexcept {
        active=false;if(!validAdaptiveTransfer(cfg,rate))return false;
        s=cfg;active=s.enabled&&s.strength>0&&s.limitDb>0;
        if(active){
            for(std::size_t k=0;k<3;++k){filter[k]=-std::expm1(-6.2831853071795864769*s.crossover[k]/rate);}
            const Triple ms{{2,25,150}};
            for(std::size_t k=0;k<3;++k)detector[k]=-std::expm1(-1000/(rate*ms[k]));
            smoothing=-std::expm1(-1000/(rate*s.smoothMs));hop=std::max(1,int(std::lround(rate*.001)));
        }
        reset();return true;
    }
    void reset() noexcept {low={};energy={};current.fill(1);target.fill(1);phase=0;}
    void process(float& l,float& r) noexcept {
        if(!active)return;
        if(!std::isfinite(l))l=0;
        if(!std::isfinite(r))r=0;
        const std::array<double,2> x{{(double(l)+r)*.5,(double(l)-r)*.5}};
        std::array<double,8> bands{};
        update(0,x[0]);
        for(std::size_t c=0;c<2;++c){
            double previous=0;
            for(std::size_t k=0;k<3;++k){auto& a=low[c][k];a+=filter[k]*(x[c]-a);if(std::abs(a)<1e-30)a=0;bands[2*k+c]=a-previous;previous=a;}
            bands[6+c]=x[c]-previous;
        }
        for(std::size_t k=0;k<8;++k)update(k+1,bands[k]);
        if(phase==0){
            const double gf=level(energy[0][0]),gm=level(energy[0][1]),gs=level(energy[0][2]);
            for(std::size_t k=0;k<8;++k){
                const auto& p=energy[k+1];const double f=level(p[0]),m=level(p[1]),slow=level(p[2]);
                const double width=level(energy[(k&~std::size_t(1))+2][1])-level(energy[(k&~std::size_t(1))+1][1]);
                const std::array<double,8> v{{1,feature((gm+24)/20),feature((gf-gm)/20),feature((gm-gs)/20),feature((m+36)/20),feature((f-m)/20),feature((m-slow)/20),feature((width+20)/20)}};
                double db=0;for(std::size_t j=0;j<8;++j)db+=v[j]*s.weights[k][j];
                target[k]=std::pow(10.,std::clamp(db*s.strength,-s.limitDb,s.limitDb)/20);
            }
        }
        double mid=x[0],side=x[1];
        for(std::size_t k=0;k<8;++k){current[k]+=smoothing*(target[k]-current[k]);const auto change=bands[k]*(current[k]-1);if(k%2)side+=change;else mid+=change;}
        if(++phase>=hop)phase=0;
        l=float(mid+side);r=float(mid-side);
    }
};
}
