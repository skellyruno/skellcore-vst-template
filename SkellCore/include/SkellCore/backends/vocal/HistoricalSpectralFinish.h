#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace skellcore::matched {
// Causal research replacement for the historical R153 centered-STFT finish.
// Same seven-feature layout and frozen 2x11x7 coefficients, but the analysis
// uses causal complementary bands and trailing statistics. Not waveform parity.
struct HistoricalSpectralSettings {
    bool enabled=false;
    std::array<std::array<std::array<double,7>,11>,2> coefficients{};
    double strength=0, sideStrength=1, limitDb=3, trimDb=0;
};
inline bool validHistoricalSpectral(const HistoricalSpectralSettings& s) noexcept {
    auto bound=[](double x,double lo,double hi){return std::isfinite(x)&&x>=lo&&x<=hi;};
    if(!bound(s.strength,0,1)||!bound(s.sideStrength,0,1)||!bound(s.limitDb,0,3)||!bound(s.trimDb,-12,12))return false;
    for(const auto& ch:s.coefficients)for(const auto& band:ch)for(double x:band)if(!bound(x,-4,4))return false;
    return true;
}
class HistoricalSpectralFinish {
    static constexpr std::size_t bands=11, history=15;
    static constexpr std::array<double,bands-1> edges{125,250,500,1000,1800,3000,5000,8000,12000,16000};
    struct Lowpass {
        double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
        void prepare(double rate,double hz) noexcept {
            *this={};
            if(hz>=rate*.5)return;
            const double k=std::tan(3.14159265358979323846*hz/rate);
            const double n=1/(1+1.4142135623730951*k+k*k);
            b0=k*k*n;b1=2*b0;b2=b0;a1=2*(k*k-1)*n;a2=(1-1.4142135623730951*k+k*k)*n;
        }
        double process(double x) noexcept {
            const double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;
            if(std::abs(z1)<1e-30)z1=0;
            if(std::abs(z2)<1e-30)z2=0;
            return y;
        }
    };
    // Minimum-phase shelf cascade follows the historical log-frequency gain
    // curve without summing differently phased, non-unity filter-bank paths.
    struct Shelf {
        std::array<double,5> a{1,0,0,0,0},delta{};
        double x1=0,x2=0,y1=0,y2=0,w=0,c=1,si=0;
        void prepare(double rate,double hz) noexcept { *this={};w=hz;const double q=2*3.14159265358979323846*std::min(hz,rate*.499)/rate;c=std::cos(q);si=std::sin(q); }
        void target(double db,std::size_t n) noexcept {
            const double A=std::pow(10.,db/40),ap=A+1,am=A-1;
            const double v=std::sqrt(2*A)*si;
            const double a0=ap+am*c+v;
            const std::array<double,5> t{A*(ap-am*c+v)/a0,2*A*(am-ap*c)/a0,A*(ap-am*c-v)/a0,-2*(am+ap*c)/a0,(ap+am*c-v)/a0};
            for(std::size_t i=0;i<a.size();++i)delta[i]=(t[i]-a[i])/double(n);
        }
        double process(double x) noexcept {
            for(std::size_t i=0;i<a.size();++i)a[i]+=delta[i];
            const double y=a[0]*x+a[1]*x1+a[2]*x2-a[3]*y1-a[4]*y2;
            x2=x1;x1=x;y2=y1;y1=y;
            if(std::abs(x1)<1e-30)x1=0;
            if(std::abs(x2)<1e-30)x2=0;
            if(std::abs(y1)<1e-30)y1=0;
            if(std::abs(y2)<1e-30)y2=0;
            return y;
        }
        void reset() noexcept { a={1,0,0,0,0};delta={};x1=x2=y1=y2=0; }
    };
    HistoricalSpectralSettings cfg{};
    std::array<std::array<Lowpass,bands-1>,2> filters{};
    using BandArray=std::array<double,bands>;
    using ChannelBands=std::array<BandArray,2>;
    ChannelBands energy{}, gain{}, step{}, slowSum{};
    std::array<std::array<Shelf,bands-1>,2> shelves{};
    std::array<double,2> outputGain{1,1},outputStep{};
    std::array<ChannelBands,history> dbHistory{};
    std::array<std::array<double,2>,history> totalHistory{};
    std::array<double,2> totalSum{};
    std::size_t hop=512,tick=0,write=0,filled=0;
    double energyPole=0,trim=1;
    bool ready=false;
    static double db(double x) noexcept {return 10*std::log10(std::max(x,1e-12));}
    void update() noexcept {
        ChannelBands levels{};std::array<double,2> total{};
        for(std::size_t c=0;c<2;++c){double sum=0;for(std::size_t b=0;b<bands;++b){
            // Hann-normalized one-sided STFT power: approximate calibration.
            const double e=.75*energy[c][b];levels[c][b]=db(e);sum+=e;
        }total[c]=db(sum);}
        const std::size_t count=std::min(filled+1,history);
        for(std::size_t c=0;c<2;++c){totalSum[c]+=total[c]-(filled==history?totalHistory[write][c]:0.);totalHistory[write][c]=total[c];
            for(std::size_t b=0;b<bands;++b){slowSum[c][b]+=levels[c][b]-(filled==history?dbHistory[write][c][b]:0.);dbHistory[write][c][b]=levels[c][b];}}
        ChannelBands desiredDb{};
        for(std::size_t c=0;c<2;++c){const double globalSlow=totalSum[c]/double(count);double fast=0;const auto fastCount=std::min(count,std::size_t(3));
            for(std::size_t k=0;k<fastCount;++k){fast+=totalHistory[(write+history-k)%history][c];}
            fast/=double(fastCount);
            for(std::size_t b=0;b<bands;++b){const double level=levels[c][b],slow=slowSum[c][b]/double(count);
                const std::array<double,7> f{1.,std::clamp((level+40)/30,-3.,2.),std::clamp((level-slow)/15,-3.,3.),std::clamp((level-total[c])/35,-3.,1.),std::clamp((total[0]+40)/25,-3.,2.),std::clamp((fast-globalSlow)/15,-3.,3.),std::clamp((total[1]-total[0])/30,-3.,1.)};
                double g=0;for(std::size_t k=0;k<f.size();++k)g+=cfg.coefficients[c][b][k]*f[k];
                g=std::clamp(g*cfg.strength*(c?cfg.sideStrength:1.),-cfg.limitDb,cfg.limitDb);
                desiredDb[c][b]=g;
            }
        }
        for(std::size_t c=0;c<2;++c){
            outputStep[c]=(std::pow(10.,desiredDb[c].back()/20)-outputGain[c])/double(hop);
            for(std::size_t b=0;b+1<bands;++b)shelves[c][b].target(desiredDb[c][b]-desiredDb[c][b+1],hop);
        }
        filled=count;write=(write+1)%history;
    }
public:
    bool prepare(double rate,const HistoricalSpectralSettings& settings) noexcept {
        ready=false;if(!std::isfinite(rate)||rate<32000||rate>192000||!validHistoricalSpectral(settings))return false;
        cfg=settings;hop=std::size_t(std::lround(512*rate/44100.));
        energyPole=-std::expm1(-1/(rate*(2048./44100./2)));
        trim=std::pow(10.,cfg.trimDb/20);
        for(auto& channel:filters)for(std::size_t b=0;b<edges.size();++b)channel[b].prepare(rate,edges[b]);
        std::array<double,bands> centers{};
        for(std::size_t b=0;b<bands;++b){const double lo=b?edges[b-1]:25.,hi=b+1==bands?22051.:edges[b];centers[b]=std::sqrt(lo*hi);}
        for(auto& channel:shelves)for(std::size_t b=0;b+1<bands;++b)channel[b].prepare(rate,std::sqrt(centers[b]*centers[b+1]));
        reset();ready=true;return true;
    }
    void reset() noexcept {
        tick=write=filled=0;energy={};step={};slowSum={};dbHistory={};totalHistory={};totalSum={};
        for(auto& g:gain)g.fill(1);
        for(auto& channel:filters)for(auto& f:channel)f.z1=f.z2=0;
        for(auto& channel:shelves)for(auto& f:channel)f.reset();
        outputGain={1,1};outputStep={};
    }
    static constexpr int latency() noexcept {return 0;}
    void process(float& l,float& r) noexcept {
        if(!ready||!cfg.enabled)return;
        if(!std::isfinite(l))l=0;
        if(!std::isfinite(r))r=0;
        if(cfg.strength==0||cfg.limitDb==0){l=float(double(l)*trim);r=float(double(r)*trim);return;}
        const std::array<double,2> x{(double(l)+r)*.5,(double(l)-r)*.5};std::array<double,2> y{};
        for(std::size_t c=0;c<2;++c){double previous=0;
            // Telescoping complementary bands: unity gains are transparent.
            for(std::size_t b=0;b<bands;++b){const double low=b+1==bands?x[c]:filters[c][b].process(x[c]);const double v=low-previous;previous=low;
                energy[c][b]+=energyPole*(v*v-energy[c][b]);if(energy[c][b]<1e-30)energy[c][b]=0;
            }
            y[c]=x[c];for(auto& shelf:shelves[c])y[c]=shelf.process(y[c]);
            outputGain[c]+=outputStep[c];y[c]*=outputGain[c];
        }
        if(++tick==hop){tick=0;update();}
        const double a=(y[0]+y[1])*trim,b=(y[0]-y[1])*trim;
        if(std::isfinite(a)&&std::isfinite(b)&&std::abs(a)<=std::numeric_limits<float>::max()&&std::abs(b)<=std::numeric_limits<float>::max()){l=float(a);r=float(b);}else l=r=0;
    }
};
}
