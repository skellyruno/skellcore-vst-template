#pragma once
// Frozen source-only vocal stages shared by Sound Match consumers.
// Prepared off callback. No allocation, locks, file access or reference audio.
#include "MatchedVocalCompressor.h"
#include <array>
#include <algorithm>
#include <cmath>
namespace skellcore::matched {
constexpr double pi=3.14159265358979323846;
struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0;
    std::array<double,2> z1{},z2{};
    void reset() noexcept {z1={};z2={};}
    void pass(double rate,double hz,double q,bool high) noexcept {
        const double w=2*pi*hz/rate,c=std::cos(w),a=std::sin(w)/(2*q),d=1+a;
        b0=(high?1+c:1-c)/(2*d);b1=(high?-2:2)*b0;b2=b0;a1=-2*c/d;a2=(1-a)/d;reset();
    }
    void bell(double rate,double hz,double q,double db) noexcept {
        const double w=2*pi*hz/rate,a=std::pow(10.,db/40),al=std::sin(w)/(2*q),d=1+al/a;
        b0=(1+al*a)/d;b1=-2*std::cos(w)/d;b2=(1-al*a)/d;a1=b1;a2=(1-al/a)/d;reset();
    }
    double tick(double x,int c) noexcept {
        const double y=b0*x+z1[c];z1[c]=b1*x-a1*y+z2[c];z2[c]=b2*x-a2*y;
        if(std::abs(z1[c])<1e-30)z1[c]=0;if(std::abs(z2[c])<1e-30)z2[c]=0;
        return y;
    }
};
struct Bell {double hz=1000,q=1,db=0;};
struct BandModel {
    bool enabled=false;int edgeCount=0;std::array<int,8> edges{};
    double scale=-24,strength=0;std::array<std::array<double,7>,9> weights{};
};
struct DirectSettings {
    double highpassHz=0,inputDb=0,preCompDb=0,deess=0,drive=0;
    int bellCount=0,postCount=0;
    std::array<Bell,8> bells{},post{};
    CompressorSettings compressor{};
    BandModel band;
};
inline bool in(double x,double lo,double hi) noexcept {return std::isfinite(x)&&lo<=x&&x<=hi;}
inline bool valid(const DirectSettings& s,double rate) noexcept {
    if(!in(rate,32000,192000)||!in(s.highpassHz,0,std::min(999.,rate*.45))||!in(s.inputDb,-24,24)||!in(s.preCompDb,-24,24)||!in(s.deess,0,1)||!in(s.drive,0,4)||s.bellCount<0||s.bellCount>8||s.postCount<0||s.postCount>8)return false;
    for(int k=0;k<s.bellCount+s.postCount;++k){const auto& b=k<s.bellCount?s.bells[k]:s.post[k-s.bellCount];if(!in(b.hz,20,rate*.489)||!in(b.q,.2,12)||!in(b.db,-18,18))return false;}
    if(s.band.enabled){const auto& b=s.band;if(b.edgeCount<1||b.edgeCount>8||!in(b.scale,-100.000001,31)||!in(b.strength,0,1))return false;int prior=0;for(int k=0;k<b.edgeCount;++k){if(b.edges[k]<=prior||b.edges[k]<40||b.edges[k]>std::min(18000.,rate*.45))return false;prior=b.edges[k];}for(int k=0;k<=b.edgeCount;++k)for(double v:b.weights[k])if(!in(v,-12,12))return false;}
    StreamingCompressor test;return test.prepare(rate,s.compressor);
}
// Causal two-times-oversampled nonlinear residual. The 41-tap Kaiser filters
// use the same mathematical design as the offline study, with 20 real samples
// of declared delay instead of removing the delay using future file samples.
class ResidualSaturation {
    std::array<double,41> h{};
    std::array<std::array<double,2>,21> input{};
    std::array<std::array<double,2>,41> diff{};
    std::array<std::array<double,2>,20> dry{};
    int ip=0,dp=0,yp=0;double amount=0;
    static double i0(double x) noexcept {double sum=1,term=1;for(int k=1;k<40;++k){term*=x*x/(4*k*k);sum+=term;if(term<sum*1e-16)break;}return sum;}
public:
    void prepare(double drive) noexcept {
        amount=drive;double sum=0;
        for(int n=0;n<41;++n){const double k=n-20.,r=k/20.,v=k==0?.5:std::sin(pi*.5*k)/(pi*k);h[n]=v*i0(5*std::sqrt(std::max(0.,1-r*r)))/i0(5);sum+=h[n];}
        for(auto& v:h)v/=sum;reset();
    }
    void reset() noexcept {input={};diff={};dry={};ip=dp=yp=0;}
    int latency()const noexcept{return amount>0?20:0;}
    std::array<float,2> process(double l,double r) noexcept {
        if(amount<=0)return {float(l),float(r)};
        input[ip]={l,r};const auto delayed=dry[yp];dry[yp]={l,r};yp=(yp+1)%20;
        std::array<double,2> wet{};
        for(int phase=0;phase<2;++phase){
            for(int c=0;c<2;++c){double u=0;for(int k=0;2*k+phase<41;++k)u+=2*h[2*k+phase]*input[(ip+21-k)%21][c];diff[dp][c]=std::tanh(u*amount)/amount-u;
                if(phase==0)for(int k=0;k<41;++k)wet[c]+=h[k]*diff[(dp+41-k)%41][c];}
            dp=(dp+1)%41;
        }
        ip=(ip+1)%21;return {float(delayed[0]+wet[0]),float(delayed[1]+wet[1])};
    }
};
class DirectBandModel {
    BandModel s;std::array<Biquad,8> low{};int hop=441,pos=0;bool first=true;
    std::array<double,10> power{},fast{},slow{};
    std::array<double,9> current{},target{},smoothed{};
public:
    void prepare(double rate,const BandModel& model) noexcept {s=model;hop=std::max(1,int(std::lround(rate*.01)));for(int k=0;k<s.edgeCount;++k)low[k].pass(rate,s.edges[k],std::sqrt(.5),false);reset();}
    void reset() noexcept {pos=0;first=true;power={};fast={};slow={};current={};target={};smoothed={};for(auto& f:low)f.reset();}
    std::array<float,2> process(float l,float r) noexcept {
        if(!s.enabled)return {l,r};
        std::array<std::array<float,2>,9> bands{};std::array<float,2> previous{};
        for(int k=0;k<s.edgeCount;++k){const std::array<float,2> next{float(low[k].tick(l,0)),float(low[k].tick(r,1))};bands[k]={next[0]-previous[0],next[1]-previous[1]};previous=next;}
        bands[s.edgeCount]={l-previous[0],r-previous[1]};std::array<float,2> out{l,r};
        power[0]+=(double(l)*l+double(r)*r)*.5;
        for(int k=0;k<=s.edgeCount;++k){auto b=bands[k];power[k+1]+=(double(b[0])*b[0]+double(b[1])*b[1])*.5;
            const float delta=float(std::pow(10.,(current[k]+(target[k]-current[k])*pos/hop)/20)-1);out[0]+=b[0]*delta;out[1]+=b[1]*delta;}
        if(++pos==hop){
            std::array<std::array<double,4>,10> features{};
            for(int k=0;k<=s.edgeCount+1;++k){const double e=std::clamp(20*std::log10(std::max(std::sqrt(power[k]/hop),1e-7))-s.scale,-65.,25.)/20;
                fast[k]=first?e:.6*e+.4*fast[k];slow[k]=first?e:.08*e+.92*slow[k];features[k]={1,fast[k],slow[k],std::clamp(fast[k]-slow[k],-1.5,1.5)};}
            for(int k=0;k<=s.edgeCount;++k){double raw=0;for(int j=0;j<4;++j)raw+=features[0][j]*s.weights[k][j];for(int j=0;j<3;++j)raw+=features[k+1][j+1]*s.weights[k][j+4];raw=std::clamp(raw*s.strength,-12.,12.);smoothed[k]=first?raw:.45*raw+.55*smoothed[k];current[k]=target[k];target[k]=smoothed[k];}
            first=false;pos=0;power={};
        }
        return out;
    }
};
class VocalDirect {
    DirectSettings s;std::array<Biquad,2> hp{};std::array<Biquad,8> bells{},post{};Biquad sib;
    StreamingCompressor comp,sibComp;ResidualSaturation sat;DirectBandModel bands;
    double input=1,pre=1;int warm=0;
public:
    bool prepare(double rate,const DirectSettings& settings) noexcept {
        if(!valid(settings,rate))return false;s=settings;input=std::pow(10.,s.inputDb/20);pre=std::pow(10.,s.preCompDb/20);
        hp={};if(s.highpassHz>0){hp[0].pass(rate,s.highpassHz,.541196100146197,true);hp[1].pass(rate,s.highpassHz,1.306562964876377,true);}
        for(int k=0;k<s.bellCount;++k)bells[k].bell(rate,s.bells[k].hz,s.bells[k].q,s.bells[k].db);
        for(int k=0;k<s.postCount;++k)post[k].bell(rate,s.post[k].hz,s.post[k].q,s.post[k].db);
        if(!comp.prepare(rate,s.compressor))return false;
        CompressorSettings ds;ds.fastMs=1.2;ds.slowMs=42;ds.threshold=-30;ds.slope=.58;if(!sibComp.prepare(rate,ds))return false;
        sib.pass(rate,5700,std::sqrt(.5),true);sat.prepare(s.drive);bands.prepare(rate,s.band);reset();return true;
    }
    void reset() noexcept {for(auto& f:hp)f.reset();for(auto& f:bells)f.reset();for(auto& f:post)f.reset();sib.reset();comp.reset();sibComp.reset();sat.reset();bands.reset();warm=0;}
    int latency()const noexcept{return sat.latency();}
    bool process(float& l,float& r) noexcept {
        double a=std::isfinite(l)?l:0,b=std::isfinite(r)?r:0;
        if(s.highpassHz>0){for(auto& f:hp){a=f.tick(a,0);b=f.tick(b,1);}a=float(a);b=float(b);}
        l=float(a*input);r=float(b*input);
        for(int k=0;k<s.bellCount;++k){l=float(bells[k].tick(l,0));r=float(bells[k].tick(r,1));}
        l=float(l*pre);r=float(r*pre);comp.process(&l,&r,1);a=l;b=r;
        if(s.deess>0){const double hl=sib.tick(a,0),hr=sib.tick(b,1);float sl=float(hl),sr=float(hr);sibComp.process(&sl,&sr,1);a+=s.deess*(sl-hl);b+=s.deess*(sr-hr);}
        auto y=sat.process(a,b);l=y[0];r=y[1];
        for(int k=0;k<s.postCount;++k){l=float(post[k].tick(l,0));r=float(post[k].tick(r,1));}
        if(warm++<latency()){l=r=0;return false;}
        y=bands.process(l,r);l=y[0];r=y[1];return true;
    }
};
} // namespace skellcore::matched
