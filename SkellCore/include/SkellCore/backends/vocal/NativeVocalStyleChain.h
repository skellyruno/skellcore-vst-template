#pragma once
#include "MatchedVocalDirect.h"
#include "MatchedVocalDelay.h"
#include "MatchedWetDucker.h"
#include "MatchedVocalFinish.h"
#include "MatchedAdaptiveTransfer.h"
#include <SkellCore/intelligence/MatchSparseEcho.h>
#include <array>
#include <complex>
namespace skellcore::matched {
// Second-order Butterworth prototype, transformed to a fourth-order bandpass.
// Recompute at host rate: retaining 44.1 kHz coefficients detunes a 48/96 kHz DAW.
inline std::array<std::array<double,6>,2> sendBandpass(double rate,double high){
    using C=std::complex<double>;const double fs=2*rate;
    const double lo=fs*std::tan(pi*220/rate),hi=fs*std::tan(pi*high/rate),bw=hi-lo,center=lo*hi;
    std::array<C,4> analog{};int at=0;
    for(double sign:{-1.,1.}){const C p(-std::sqrt(.5),sign*std::sqrt(.5));const C term=bw*p;
        const C root=std::sqrt(term*term-4*center);analog[at++]=(term+root)*.5;analog[at++]=(term-root)*.5;}
    C denominator=1;std::array<C,2> poles{};at=0;
    for(C p:analog){denominator*=fs-p;C z=(fs+p)/(fs-p);if(z.imag()>0)poles[at++]=z;}
    if(std::norm(poles[0])>std::norm(poles[1]))std::swap(poles[0],poles[1]);
    const double gain=bw*bw*fs*fs/denominator.real();
    return {{{{gain,2*gain,gain,1,-2*poles[0].real(),std::norm(poles[0])}},{{1,-2,1,1,-2*poles[1].real(),std::norm(poles[1])}}}};
}
struct VocalStyleSettings {
    DirectSettings direct;
    VocalFinishSettings finish;
    AdaptiveTransferSettings adaptive;
    skellcore::soundmatch::MatchSparseEcho::Recipe sparseEcho;
    std::array<int,8> modulation{};
    std::array<int,15> room{};
    // Optional 44.1 kHz design receipt; processing coefficients use host rate.
    std::array<std::array<double,6>,2> sendSos{{{{1,0,0,1,0,0}},{{1,0,0,1,0,0}}}};
    double delaySeconds=.24,feedback=.22,offsetMs=13,delayMod=0,sendHighHz=5800;
    double duckDepth=.55,duckReleaseMs=150,motionMix=0,echoMix=0,roomMix=0,wetWidth=1,outputDb=0;
};
inline bool validSparseEcho(const skellcore::soundmatch::MatchSparseEcho::Recipe& r) noexcept {
    if(r.count==0)return true;
    if(r.count>6||r.rate<32000||r.rate>192000||r.lags[0]!=0)return false;
    std::array<double,2> sum{};
    for(std::size_t i=0;i<r.count;++i){
        if(r.lags[i]<0||r.lags[i]>2.2*r.rate)return false;
        for(std::size_t j=0;j<i;++j)if(r.lags[i]==r.lags[j])return false;
        for(std::size_t k=0;k<4;++k)for(std::size_t c=0;c<2;++c){const double v=r.matrix[4*i+k][c];if(!in(v,-8,8))return false;sum[c]+=std::abs(v);}
    }
    return sum[0]<=16&&sum[1]<=16;
}
inline bool valid(const VocalStyleSettings& s,double rate) noexcept {
    if(!validAdaptiveTransfer(s.adaptive,rate)||!validSparseEcho(s.sparseEcho)||!validFinish(s.finish,rate)||!valid(s.direct,rate)||!in(s.delaySeconds,.025,2)||!in(s.feedback,0,.8)||!in(s.offsetMs,0,50)||!in(s.delayMod,0,.25)||!in(s.sendHighHz,1000,std::min(12000.,rate*.45))||!in(s.duckDepth,0,1)||!in(s.duckReleaseMs,50,1500)||!in(s.motionMix,0,1)||!in(s.echoMix,0,1)||!in(s.roomMix,0,1)||!in(s.wetWidth,.25,4)||!in(s.outputDb,-48,18))return false;
    for(const auto& f:s.sendSos){for(double v:f)if(!in(v,-4,4))return false;if(f[3]!=1||std::abs(f[5])>=1||1+f[4]+f[5]<=0||1-f[4]+f[5]<=0)return false;}
    return true;
}
// Consumer injects the already verified native modulation and room adapters.
// Both adapters prepare off callback and process owned planar float buffers.
// No DAW, original plugin binary, file access, locks or allocation in process.
template<class Modulation,class Room>
class NativeVocalStyleChain {
    static constexpr int capacity=512;
    VocalStyleSettings s;VocalDirect direct;VocalFinish finish;AdaptiveTransfer adaptive;skellcore::soundmatch::MatchSparseEcho sparse;StereoDelay delay;VoiceWetDucker duck;
    Modulation modulation;Room room;std::array<Biquad,2> send{};
    std::array<float,capacity> dl{},dr{},ml{},mr{},rl{},rr{};
    std::array<float,16> delayParameters{};
    std::array<float,3> mixGain{{1,1,1}};double mixPole=.001;
    double output=1,sampleRate=44100;bool ready=false;
public:
    bool prepare(double rate,const VocalStyleSettings& settings){
        ready=false;if(!valid(settings,rate)||!direct.prepare(rate,settings.direct)||!finish.prepare(rate,settings.finish)||!adaptive.prepare(rate,settings.adaptive))return false;
        if(settings.sparseEcho.count&&(!std::isfinite(rate)||std::floor(rate)!=rate||!sparse.prepare(int(rate),settings.sparseEcho)))return false;
        s=settings;sampleRate=rate;output=std::pow(10.,s.outputDb/20);mixPole=-std::expm1(-1/(rate*.02));mixGain={1,1,1};
        const auto hostSos=sendBandpass(rate,s.sendHighHz);
        for(int k=0;k<2;++k){const auto& p=hostSos[k];send[k].b0=p[0];send[k].b1=p[1];send[k].b2=p[2];send[k].a1=p[4];send[k].a2=p[5];send[k].reset();}
        if(!modulation.prepare(rate,s.modulation)||!room.prepare(rate,s.room))return false;
        delay.prepare(rate);std::array<float,16> p{};
        p[0]=float(std::log(s.delaySeconds/.025)/std::log(80.));p[1]=float(s.feedback/.94);p[2]=.6f;p[3]=float(s.offsetMs/50);
        p[4]=float(std::sqrt((220.-12)/1600));p[5]=float(std::log(s.sendHighHz/400)/std::log(45.));p[8]=.035f;p[9]=float(s.delayMod);p[10]=1;p[11]=0;p[14]=.1f;delay.set(p,120.);
        delayParameters=p;duck.prepare(rate);duck.set(true,float(s.duckDepth),-29,float(s.duckReleaseMs),7);
        ready=true;return true;
    }
    int latency()const noexcept{return ready?direct.latency():0;}
    void reset() noexcept {
        if(!ready)return;mixGain={1,1,1};direct.reset();finish.reset();adaptive.reset();if(s.sparseEcho.count)sparse.reset();for(auto& f:send)f.reset();modulation.reset();room.reset();delay.reset();delay.set(delayParameters,120.);
        duck.prepare(sampleRate);duck.set(true,float(s.duckDepth),-29,float(s.duckReleaseMs),7);
    }
    bool process(float* left,float* right,int frames,float motion=1,float echo=1,float ambience=1) noexcept {
        if(!ready||!left||!right||left==right||frames<0)return false;
        motion=std::isfinite(motion)?std::clamp(motion,0.f,2.f):1;
        echo=std::isfinite(echo)?std::clamp(echo,0.f,2.f):1;ambience=std::isfinite(ambience)?std::clamp(ambience,0.f,2.f):1;
        for(int at=0;at<frames;at+=capacity){
            const int n=std::min(capacity,frames-at);int first=n;
            for(int i=0;i<n;++i){float l=left[at+i],r=right[at+i];const bool usable=direct.process(l,r);dl[i]=l;dr[i]=r;if(usable&&first==n)first=i;
                if(usable){double a=l,b=r;for(auto& f:send){a=f.tick(a,0);b=f.tick(b,1);}ml[i]=rl[i]=float(a);mr[i]=rr[i]=float(b);sendMid[i]=(float(a)+float(b))*.5f;}else ml[i]=mr[i]=rl[i]=rr[i]=sendMid[i]=0;}
            if(first<n){modulation.process(ml.data()+first,mr.data()+first,n-first);room.process(rl.data()+first,rr.data()+first,n-first);}
            for(int i=0;i<n;++i){
                if(i<first){left[at+i]=right[at+i]=0;continue;}
                const auto e=delay.process(0,sendMid[i]);const float g=duck.processGain(dl[i],dr[i]);
                mixGain[0]+=float(mixPole*(motion-mixGain[0]));mixGain[1]+=float(mixPole*(echo-mixGain[1]));mixGain[2]+=float(mixPole*(ambience-mixGain[2]));
                const float mid=(ml[i]+mr[i])*.5f,side=(ml[i]-mr[i])*.5f;
                float wl=float(s.motionMix)*mixGain[0]*(.12f*mid+side)+float(s.echoMix)*mixGain[1]*e[0]*g+float(s.roomMix)*mixGain[2]*rl[i]*g;
                float wr=float(s.motionMix)*mixGain[0]*(.12f*mid-side)+float(s.echoMix)*mixGain[1]*e[1]*g+float(s.roomMix)*mixGain[2]*rr[i]*g;
                if(s.wetWidth!=1){const float c=(wl+wr)*.5f;wl=c+float(s.wetWidth)*(wl-c);wr=c+float(s.wetWidth)*(wr-c);}
                left[at+i]=float((dl[i]+wl)*output);right[at+i]=float((dr[i]+wr)*output);
                finish.process(left[at+i],right[at+i]);
                if(s.sparseEcho.count){const auto y=sparse.process(left[at+i],right[at+i]);left[at+i]=y[0];right[at+i]=y[1];}
                adaptive.process(left[at+i],right[at+i]);
                if(!std::isfinite(left[at+i])||!std::isfinite(right[at+i])){left[at+i]=right[at+i]=0;return false;}
            }
        }
        return true;
    }
private:
    std::array<float,capacity> sendMid{};
};
} // namespace skellcore::matched
