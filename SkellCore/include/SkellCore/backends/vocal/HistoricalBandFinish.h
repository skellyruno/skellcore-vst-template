#pragma once
#include <SkellCore/backends/vocal/MatchedVocalDirect.h>
namespace skellcore::matched {
// Frozen R146 linked band and R151 M/S band finish. No lookahead or added PDC.
struct HistoricalBandSettings {
    bool midSide=false;
    std::array<std::array<double,6>,4> linked{};
    std::array<std::array<std::array<double,5>,2>,5> stereo{};
    double ms=10,smoothMs=12,strength=0,sideStrength=1,sideDb=0,threshold=1,slope=0;
};
inline bool validHistoricalBand(const HistoricalBandSettings& s) noexcept {
    if(!in(s.ms,1,400)||!in(s.smoothMs,1,150)||!in(s.strength,0,1)||!in(s.sideStrength,0,1)||!in(s.sideDb,-24,24)||!in(s.threshold,1e-7,8)||!in(s.slope,-1,1))return false;
    for(const auto& b:s.linked)for(double c:b)if(!in(c,-5,5))return false;
    for(const auto& b:s.stereo)for(const auto& ch:b)for(double c:ch)if(!in(c,-3,3))return false;
    return true;
}
class HistoricalBandFinish {
    using Stereo=std::array<float,2>;
    HistoricalBandSettings s;
    std::array<Biquad,4> low{};
    std::array<std::array<std::array<double,3>,2>,5> energy{};
    std::array<std::array<double,2>,5> gain{};
    std::array<double,2> whole{};
    double dry=0,pole=0,fast=0,slow=0,smooth=0,wholePole=0,side=1;
    static double coeff(double rate,double ms)noexcept{return -std::expm1(-1000/(rate*ms));}
    static double level(double& e,double p,double a)noexcept{e+=a*(p-e);if(e<1e-30)e=0;return 10*std::log10(std::max(e,1e-12));}
    static double power(Stereo x)noexcept{return (double(x[0])*x[0]+double(x[1])*x[1])*.5;}
public:
    bool prepare(double rate,const HistoricalBandSettings& cfg)noexcept{
        if(!in(rate,32000,192000)||!validHistoricalBand(cfg))return false;
        s=cfg;const std::array<double,4> edges=s.midSide?std::array<double,4>{200,900,3500,8500}:std::array<double,4>{300,1600,5000,5000};
        for(std::size_t i=0;i<edges.size();++i)low[i].pass(rate,edges[i],std::sqrt(.5),false);
        pole=coeff(rate,s.midSide?20:s.ms);fast=coeff(rate,4);slow=coeff(rate,150);smooth=coeff(rate,s.smoothMs);wholePole=coeff(rate,s.midSide?30:s.ms);side=std::pow(10.,s.sideDb/20);reset();return true;
    }
    void reset()noexcept{energy={};gain={};whole={};dry=0;for(auto& f:low)f.reset();}
    Stereo process(Stereo source,Stereo input)noexcept{
        if(s.midSide)input={float((double(input[0])+input[1])*.5),float((double(input[0])-input[1])*.5)};
        const int count=s.midSide?5:4;Stereo previous{},out{};
        const double d=level(dry,power(source),pole);
        std::array<double,2> gl{};
        if(s.midSide){for(int ch=0;ch<2;++ch)gl[ch]=level(whole[ch],double(input[ch])*input[ch],wholePole);}
        else gl[0]=level(whole[0],power(input),wholePole);
        for(int b=0;b<count;++b){const Stereo next=b+1==count?input:Stereo{float(low[b].tick(input[0],0)),float(low[b].tick(input[1],1))};const Stereo v{next[0]-previous[0],next[1]-previous[1]};previous=next;
            if(s.midSide){for(int ch=0;ch<2;++ch){const double p=double(v[ch])*v[ch],e=level(energy[b][ch][0],p,pole),q=level(energy[b][ch][2],p,slow);const double f[]{1,std::clamp((e+40)/25,-3.,2.),std::clamp((e-q)/15,-3.,3.),std::clamp((e-gl[ch])/30,-3.,2.),std::clamp((gl[ch]+40)/25,-3.,2.)};double g=0;for(int k=0;k<5;++k)g+=s.stereo[b][ch][k]*f[k];gain[b][ch]+=smooth*(std::clamp(g*s.strength*(ch?s.sideStrength:1.),-3.,3.)-gain[b][ch]);out[ch]+=float(v[ch]*std::pow(10.,gain[b][ch]/20));}}
            else {const double p=power(v),e=level(energy[b][0][0],p,pole),q=level(energy[b][0][1],p,fast),z=level(energy[b][0][2],p,slow);const double f[]{1,std::clamp((d+30)/20,-3.,2.),std::clamp((gl[0]+30)/20,-3.,2.),std::clamp((e-gl[0])/20,-3.,2.),std::clamp((q-e)/12,-3.,3.),std::clamp((e-z)/12,-3.,3.)};double g=0;for(int k=0;k<6;++k)g+=s.linked[b][k]*f[k];gain[b][0]+=smooth*(std::clamp(g*s.strength,-4.,4.)-gain[b][0]);const double a=std::pow(10.,gain[b][0]/20);for(int ch=0;ch<2;++ch)out[ch]+=float(v[ch]*a);}
        }
        if(s.midSide)return {out[0]+out[1],out[0]-out[1]};
        const double m=(double(out[0])+out[1])*.5,z=(double(out[0])-out[1])*.5*side;out={float(m+z),float(m-z)};
        const double p=std::max(std::abs(double(out[0])),std::abs(double(out[1]))),g=std::pow(std::clamp(p/s.threshold,1.,8.),s.slope);return {float(out[0]*g),float(out[1]*g)};
    }
};
}
