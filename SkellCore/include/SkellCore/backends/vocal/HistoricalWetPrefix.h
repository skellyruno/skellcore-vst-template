#pragma once
#include "MatchedHistoricalModel.h"
#include <SkellCore/intelligence/MatchSparseEcho.h>
#include <memory>
namespace skellcore::matched {
// R143 wet prefix: legacy causal envelope, one serial historical transfer,
// and the existing shared sparse echo. The serialized lead is summed with root.
class HistoricalWetModulation {
public:
    virtual ~HistoricalWetModulation()=default;
    virtual bool prepare(int rate,const std::array<int,8>& raw)=0;
    virtual void reset()noexcept=0;
    virtual void process(float* l,float* r,int n)noexcept=0;
    // Implementations with a proven silent-clock fast path can override this.
    // The default preserves exact legacy chunking for other modulators.
    virtual void resetWithSilentPreroll(int frames)noexcept {
        reset();
        std::array<float,127> l{},r{};
        for(int pos=0;pos<frames;){
            const int n=std::min(127,frames-pos);
            l.fill(0);r.fill(0);process(l.data(),r.data(),n);pos+=n;
        }
    }
};
struct HistoricalWetSettings {
    bool enabled=false,legacy=true,modulation=false;
    std::array<int,8> raw{};
    int prerollFrames=0;
    double wetMix=0;
    std::vector<float> eq;
    std::array<double,6> dynamics{};
    double trimDb=0,ceilingDb=-1,sideDb=0,serialTrimDb=0,echoTrimDb=0;
    HistoricalModelSettings serial;
    skellcore::soundmatch::MatchSparseEcho::Recipe echo;
};
inline bool validHistoricalWet(const HistoricalWetSettings& s) noexcept {
    if(!s.enabled)return true;
    auto bound=[](double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;};
    if(!bound(s.trimDb,-48,18)||!bound(s.serialTrimDb,-48,18)||!bound(s.echoTrimDb,-48,18)||!bound(s.sideDb,-24,24)||!bound(s.ceilingDb,-24,-1)||s.eq.size()>513)return false;
    double norm=0;for(float v:s.eq){if(!bound(v,-8,8))return false;norm+=std::abs(double(v));}if(norm>8)return false;
    for(double v:s.dynamics)if(!bound(v,-30,30))return false;
    if(s.modulation){
        constexpr std::array<int,8> lo{1,0,0,0,0,-128,-128,-128},hi{9,1024,1024,128,128,128,128,128};
        if(!bound(s.wetMix,0,1)||s.prerollFrames<0||s.prerollFrames>8*44100||!s.serial.taps.empty())return false;
        for(std::size_t i=0;i<8;++i)if(s.raw[i]<lo[i]||s.raw[i]>hi[i])return false;
    }else if(s.serial.kind!=0||!validHistoricalModel(s.serial))return false;
    if(s.echo.count>6)return false;
    if(s.echo.count){if(s.echo.rate<32000||s.echo.rate>192000||s.echo.lags[0]!=0)return false;for(std::size_t i=0;i<s.echo.count;++i){if(s.echo.lags[i]<0||s.echo.lags[i]>2.2*s.echo.rate)return false;for(std::size_t j=0;j<i;++j)if(s.echo.lags[j]==s.echo.lags[i])return false;for(std::size_t k=0;k<4;++k)for(double v:s.echo.matrix[4*i+k])if(!bound(v,-8,8))return false;}}
    return true;
}
class HistoricalWetPrefix {
    using Stereo=std::array<float,2>;
    HistoricalMatrixIR<64> filter;
    std::unique_ptr<HistoricalModel> serial;
    std::unique_ptr<skellcore::soundmatch::MatchSparseEcho> echo;
    HistoricalWetSettings cfg;
    std::unique_ptr<HistoricalWetModulation> mod;
    int preroll=0;
    std::array<double,4> energy{},pole{};
    double gainDb=0,smooth=0,trim=1,serialTrim=1,echoTrim=1,side=1,ceiling=1,release=0;
    std::array<double,4> guard{1,1,1,1};
    int lead=0,filled=0;
    bool ready=false;
    static void scale(Stereo& x,double g) noexcept {for(auto& v:x)v=float(v*g);}
    void protect(Stereo& x,std::size_t k) noexcept {
        const double peak=std::max(std::abs(double(x[0])),std::abs(double(x[1]))),wanted=peak>ceiling?ceiling/peak:1.;
        auto& g=guard[k];g=wanted<g?wanted:std::min(wanted,g+release*(1-g));scale(x,g);
    }
public:
    void setModulation(std::unique_ptr<HistoricalWetModulation> m)noexcept{ready=false;mod=std::move(m);}
    bool prepare(double rate,const HistoricalWetSettings& s){
        ready=false;
        if(!validHistoricalWet(s)||!std::isfinite(rate)||rate<32000||rate>192000)return false;
        cfg=s;lead=0;serial.reset();echo.reset();if(!s.enabled){ready=true;return true;}
        std::array<std::vector<float>,12> taps; taps[0]=taps[3]=HistoricalModel::resampleFinishCoefficients(s.eq,rate/44100.);filter.prepare(taps,2);
        constexpr double ms[]{4,25,120,400};for(std::size_t i=0;i<4;++i)pole[i]=-std::expm1(-1000/(rate*ms[i]));
        smooth=-std::expm1(-1000/(rate*15));release=-std::expm1(-1000/(rate*60));
        trim=std::pow(10.,s.trimDb/20);serialTrim=std::pow(10.,s.serialTrimDb/20);echoTrim=std::pow(10.,s.echoTrimDb/20);side=std::pow(10.,s.sideDb/20);ceiling=std::pow(10.,s.ceilingDb/20);
        if(s.modulation){if(!mod||std::floor(rate)!=rate||!mod->prepare(int(rate),s.raw))return false;preroll=int(std::lround(s.prerollFrames*rate/44100.));}
        else{serial=std::make_unique<HistoricalModel>();if(!serial->prepare(rate,s.serial))return false;lead=serial->latency();}
        if(s.echo.count){echo=std::make_unique<skellcore::soundmatch::MatchSparseEcho>();if(!echo->prepare(int(rate),s.echo))return false;}
        ready=true;reset();return true;
    }
    int latency()const noexcept{return ready?lead:0;}
    void reset()noexcept{if(!ready||!cfg.enabled)return;energy={};gainDb=0;guard={1,1,1,1};filled=0;filter.reset();if(serial)serial->reset();if(echo)echo->reset();
        if(cfg.modulation&&mod)mod->resetWithSilentPreroll(preroll);
    }
    Stereo process(Stereo x)noexcept{
        if(!ready||!cfg.enabled)return x;
        if(cfg.legacy){
        if(!cfg.eq.empty())x=filter.process({x[0],x[1],0,0,0,0});
        const double p=(double(x[0])*x[0]+double(x[1])*x[1])*.5;std::array<double,4> db{};
        for(std::size_t i=0;i<4;++i){energy[i]+=pole[i]*(p-energy[i]);if(energy[i]<1e-30)energy[i]=0;db[i]=10*std::log10(std::max(energy[i],1e-12));}
        const std::array<double,6> f{1,std::clamp((db[1]+24)/15,-3.,2.),std::clamp((db[1]-db[2])/12,-2.,2.),std::clamp((db[2]-db[3])/12,-2.,2.),std::clamp((db[0]-db[1])/12,-2.,2.),std::clamp((db[1]+45)/15,-3.,0.)};
        double g=0;for(std::size_t i=0;i<f.size();++i)g+=cfg.dynamics[i]*f[i];gainDb+=smooth*(std::clamp(g,-8.,8.)-gainDb);scale(x,std::pow(10.,gainDb/20));scale(x,trim);protect(x,0);
        }
        if(cfg.modulation){auto m=x;mod->process(&m[0],&m[1],1);const float a=float(1-cfg.wetMix),b=float(cfg.wetMix);for(std::size_t c=0;c<2;++c)x[c]=a*x[c]+b*m[c];}
        else{serial->process(x[0],x[1]);if(filled<lead){++filled;return {};}}
        scale(x,serialTrim);protect(x,1);const double m=(double(x[0])+x[1])*.5,z=(double(x[0])-x[1])*.5*side;x={float(m+z),float(m-z)};protect(x,2);
        if(echo){x=echo->process(x[0],x[1]);scale(x,echoTrim);protect(x,3);}
        return x;
    }
};
}
