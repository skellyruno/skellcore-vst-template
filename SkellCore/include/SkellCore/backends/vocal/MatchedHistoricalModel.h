#pragma once
#include "HistoricalMatrixIR.h"
#include "HistoricalModelFinish.h"
#include <array>
#include <cmath>
#include <algorithm>
#include <vector>
namespace skellcore::matched {
// Original R144 input basis and fitted tap order [tap][basis][output].
// All model data is immutable during rendering. The original lead is reported
// to the host; direct heads and delayed FFT tiers add no further latency.
struct HistoricalModelSettings {
    int kind=0,lead=128;
    std::vector<float> taps;
    double outputDb=0,sideDb=0,slope=0,threshold=-25,limitDb=0,releaseMs=25;
    HistoricalFinishSettings finish;
    int basisCount()const noexcept{return kind==0?2:(kind==1||kind==3)?3:6;}
};
inline bool validHistoricalModel(const HistoricalModelSettings& s) noexcept {
    if(!validHistoricalFinish(s.finish))return false;
    if(s.kind<0||s.kind>4||s.lead<0||s.lead>128)return false;
    const auto channels=std::size_t(2*s.basisCount());
    if(s.taps.empty()||s.taps.size()%channels||s.taps.size()/channels>16512||std::size_t(s.lead)>=s.taps.size()/channels)return false;
    auto bound=[](double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;};
    if(!bound(s.outputDb,-48,18)||!bound(s.sideDb,-24,24)||!bound(s.slope,-.8,.8)||!bound(s.threshold,-90,0)||!(s.limitDb==0||bound(s.limitDb,-24,-1))||!bound(s.releaseMs,5,150))return false;
    std::array<double,2> sums{};for(std::size_t k=0;k<s.taps.size();++k){const float v=s.taps[k];if(!bound(v,-16,16))return false;sums[k%2]+=std::abs(v);}
    return sums[0]<=128&&sums[1]<=128;
}
class HistoricalModel {
    HistoricalMatrixIR<128> early;HistoricalMatrixIR<512> late;HistoricalFinish finish;
    std::array<double,4> energy{},pole{};
    double envelope=0,dynamicDb=0,envPole=0,dbPole=0,output=1,side=1,slope=0,threshold=-25;
    double limit=0,releasePole=0,guardGain=1;
    int kind=0,count=0,pdc=0;
    static constexpr double pi=3.14159265358979323846;
    static double sinc(double x) noexcept{return std::abs(x)<1e-12?1.:std::sin(pi*x)/(pi*x);}
    // Regrid coefficients on the control thread; preserve exact 44.1k bytes.
    static std::vector<float> regrid(const std::vector<float>& h,double ratio){
        if(ratio==1)return h;
        const auto n=std::size_t(std::ceil(h.size()*ratio));std::vector<float> out(n);
        const double cutoff=std::min(1.,ratio);
        for(std::size_t i=0;i<n;++i){const double x=i/ratio;const int centre=int(x);double v=0;
            for(int j=centre-15;j<=centre+16;++j){const double d=x-j;if(j>=0&&std::size_t(j)<h.size()&&std::abs(d)<16)v+=h[std::size_t(j)]*cutoff*sinc(cutoff*d)*(.5+.5*std::cos(pi*d/16));}
            out[i]=float(v/ratio);
        }return out;
    }
public:
    static std::vector<float> resampleFinishCoefficients(const std::vector<float>& h,double ratio){
        if(h.size()>513||!std::isfinite(ratio)||ratio<32000./44100.||ratio>192000./44100.)return {};
        return regrid(h,ratio);
    }
    bool prepare(double rate,const HistoricalModelSettings& s){
        count=0;if(!validHistoricalModel(s)||!std::isfinite(rate)||rate<32000||rate>192000)return false;
        kind=s.kind;const auto c=s.basisCount();const auto n=s.taps.size()/std::size_t(2*c);const double ratio=rate/44100.;
        pdc=int(std::lround(s.lead*ratio));output=std::pow(10.,s.outputDb/20);side=std::pow(10.,s.sideDb/20);slope=s.slope;threshold=s.threshold;limit=s.limitDb==0?0:std::pow(10.,s.limitDb/20);releasePole=-std::expm1(-1000/(rate*s.releaseMs));
        constexpr std::array<double,4> times{{3,90,85,350}};for(std::size_t i=0;i<4;++i)pole[i]=-std::expm1(-1000/(rate*((kind>=3&&i==1)?85.:times[i])));envPole=-std::expm1(-1000/(25*rate));dbPole=-std::expm1(-1000/(12*rate));
        std::array<std::vector<float>,12> earlyTaps,lateTaps;
        for(int k=0;k<2*c;++k){
            std::vector<float> original(n);for(std::size_t i=0;i<n;++i)original[i]=s.taps[i*std::size_t(2*c)+std::size_t(k)];
            // Preserve the frozen resource. Omit numerical-dust paths only
            // when their L1 gain is below 1e-10 (per unit input basis).
            // At non-native rates, apply this bound after coefficient regrid.
            if(std::all_of(original.begin(),original.end(),[](float v){return v==0;}))continue;
            auto h=regrid(original,ratio);
            double l1=0.;for(float v:h)l1+=std::abs(double(v));
            if(l1<=1e-10)continue;
            constexpr std::size_t split=1024;
            earlyTaps[std::size_t(k)].assign(h.begin(),h.begin()+std::min(split,h.size()));
            if(h.size()>split){std::fill_n(h.begin(),split,0.f);lateTaps[std::size_t(k)]=std::move(h);}
        }
        early.prepare(earlyTaps,std::size_t(c));late.prepare(lateTaps,std::size_t(c),64);
        if(!finish.prepare(rate,pdc,s.finish,regrid(s.finish.preEq,ratio),regrid(s.finish.postEq,ratio)))return false;
        count=c;reset();return true;
    }
    int latency() const noexcept{return count?pdc:0;}
    void reset() noexcept {energy={};envelope=dynamicDb=0;guardGain=1;early.reset();late.reset();finish.reset();}
    void process(float& l,float& r) noexcept {
        if(!count)return;
        if(!std::isfinite(l))l=0;
        if(!std::isfinite(r))r=0;
        const float dryL=l,dryR=r;
        const float m=(l+r)*.5f;std::array<float,6> b{{m,(l-r)*.5f,0,0,0,0}};
        if(kind){const double p=kind>=3?double(m)*m:(double(l)*l+double(r)*r)*.5;for(std::size_t k=0;k<4;++k){energy[k]+=pole[k]*(p-energy[k]);if(energy[k]<1e-30)energy[k]=0;}
            const double e=std::sqrt(std::max({energy[0],energy[1],1e-12}));const double g=std::clamp(e/.063,.03,30.);
            b[1]=float(m*(std::clamp(std::pow(g,-.5),.2,4.)-1));b[2]=float(m*(std::clamp(std::pow(g,-.85),.1,6.)-1));
            if(kind==2||kind==4){const double a=std::sqrt(std::max(energy[0],1e-12)),v=std::sqrt(std::max(energy[2],1e-12)),w=std::sqrt(std::max(energy[3],1e-12));b[3]=float(m*(std::clamp(a/(v+1e-6),.2,4.)-1));b[4]=float(m*(std::clamp(v/(w+1e-6),.2,4.)-1));b[5]=kind==4?float(double(m)*std::abs(double(m))/(.08+std::abs(double(m)))):m*std::abs(m)/(.08f+std::abs(m));}
        }
        auto y=early.process(b);const auto tail=late.process(b);y[0]+=tail[0];y[1]+=tail[1];finish.first(y[0],y[1]);
        if(slope!=0){const double p=(double(y[0])*y[0]+double(y[1])*y[1])*.5;envelope+=envPole*(p-envelope);if(envelope<1e-30)envelope=0;dynamicDb+=dbPole*(std::clamp(slope*(10*std::log10(std::max(envelope,1e-12))-threshold),-8.,8.)-dynamicDb);}
        const double gain=output*(slope==0?1.:std::pow(10.,dynamicDb/20));const double mid=(double(y[0])+y[1])*.5,z=(double(y[0])-y[1])*.5*side;
        l=float((mid+z)*gain);r=float((mid-z)*gain);if(!std::isfinite(l)||!std::isfinite(r)){l=r=0;return;}
        // Linked instantaneous sample ceiling; no lookahead or extra PDC.
        // Intersample safety remains a separate oversampled qualification gate.
        if(limit>0){const double p=std::max(std::abs(double(l)),std::abs(double(r)));const double target=p>limit?limit/p:1.;guardGain=target<guardGain?target:std::min(target,guardGain+releasePole*(1-guardGain));l=float(l*guardGain);r=float(r*guardGain);}
        finish.second(dryL,dryR,l,r);
    }
};
}
