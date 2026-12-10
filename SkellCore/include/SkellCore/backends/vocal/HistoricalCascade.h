#pragma once
#include "MatchedHistoricalModel.h"
#include "HistoricalBandFinish.h"
#include "HistoricalWetPrefix.h"
#include "HistoricalSpectralFinish.h"
#include "MatchedWetDucker.h"
#include <SkellCore/backends/vocal/MatchedVocalDirect.h>
#include <memory>
#include <limits>
namespace skellcore::matched {
// Bounded DAG of the original R144/R145/R146 operations. All branches share
// a single causal historical transfer, one aligned dry signal and one PDC.
// Versioned separately from the unrecovered R175 model-v5 serialization.
enum class HistoricalNodeKind { correction, curve, envelope, blend, preserve, gain, band, spectral, echoTail };
struct HistoricalNodeSettings {
    HistoricalNodeKind kind=HistoricalNodeKind::gain;
    int a=0,b=0;
    HistoricalFinishSettings correction;
    HistoricalBandSettings band;
    HistoricalSpectralSettings spectral;
    skellcore::soundmatch::MatchSparseEcho::Recipe echo;
    double duck=0,duckThreshold=-30,duckRelease=120;
    std::vector<double> knots,values;
    std::array<double,7> eq{};
    std::array<double,12> weights{};
    double ms=25,smoothMs=8,strength=0,sideDb=0,threshold=1,ratio=1,slope=0;
    double mix=0,guard=0,alignDb=0,expansion=0,trimDb=0,limitDb=0;
};
struct HistoricalCascadeSettings {
    double projectionDb=0.;
    HistoricalModelSettings root;
    HistoricalWetSettings wet, postWet;
    std::vector<HistoricalNodeSettings> nodes;
};
inline bool validHistoricalCascade(const HistoricalCascadeSettings& s) noexcept {
    if(s.projectionDb!=0.&&!in(s.projectionDb,-6.,-1.))return false;
    if((s.postWet.enabled && (!s.postWet.modulation || s.postWet.echo.count!=0 || !validHistoricalWet(s.postWet)))||!validHistoricalWet(s.wet)||!validHistoricalModel(s.root)||s.nodes.empty()||s.nodes.size()>12)return false;
    for(std::size_t i=0;i<s.nodes.size();++i){
        const auto& n=s.nodes[i];
        if(n.a<0||std::size_t(n.a)>i||n.b<0||std::size_t(n.b)>i||!in(n.trimDb,-48,18)||!(n.limitDb==0||in(n.limitDb,-24,-1)))return false;
        switch(n.kind){
            case HistoricalNodeKind::correction:
                if(!n.correction.enabled||!n.correction.postEnabled||!n.correction.preEq.empty()||!validHistoricalFinish(n.correction))return false;
                break;
            case HistoricalNodeKind::curve:
                if(n.knots.size()<2||n.knots.size()>8||n.knots.size()!=n.values.size()||!in(n.ms,1,400)||!in(n.threshold,1e-7,8)||!in(n.ratio,1,20))return false;
                for(std::size_t j=0;j<n.knots.size();++j)if(!in(n.knots[j],-120,12)||!in(n.values[j],-12,12)||(j&&n.knots[j]<=n.knots[j-1]))return false;
                break;
            case HistoricalNodeKind::envelope:
                if(!in(n.strength,0,1)||!in(n.smoothMs,1,100)||!in(n.threshold,1e-7,8)||!in(n.slope,-1,1))return false;
                for(double w:n.weights)if(!in(w,-12,12))return false;
                break;
            case HistoricalNodeKind::blend:
            case HistoricalNodeKind::preserve:
                if(!in(n.mix,0,1)||!in(n.guard,0,1)||!in(n.threshold,1e-7,8)||!in(n.alignDb,-24,24)||!in(n.expansion,0,1))return false;
                break;
            case HistoricalNodeKind::band:if(!validHistoricalBand(n.band))return false;break;
            case HistoricalNodeKind::spectral:if(!n.spectral.enabled||!validHistoricalSpectral(n.spectral))return false;break;
            case HistoricalNodeKind::echoTail:
                if(!in(n.duck,0,1)||!in(n.duckThreshold,-60,-12)||!in(n.duckRelease,50,1500)||!n.echo.count||n.echo.count>6||n.echo.rate!=44100||n.echo.lags[0]!=0)return false;
                for(std::size_t k=0;k<n.echo.count;++k){if(n.echo.lags[k]<0||n.echo.lags[k]>97020)return false;for(std::size_t j=0;j<k;++j)if(n.echo.lags[k]==n.echo.lags[j])return false;for(std::size_t basisIndex=0;basisIndex<4;++basisIndex)for(double c:n.echo.matrix[k*4+basisIndex])if(!in(c,k?-.5:0,k?.5:0))return false;}
                break;
            case HistoricalNodeKind::gain:break;
            default:return false;
        }
        if(!in(n.sideDb,-24,24))return false;
        for(double e:n.eq)if(!in(e,-12,12))return false;
    }
    return true;
}
class HistoricalCascade {
    using Stereo=std::array<float,2>;
    struct Node {
        HistoricalNodeSettings s;
        std::unique_ptr<HistoricalFinish> finish;
        std::unique_ptr<HistoricalBandFinish> band;
        std::unique_ptr<HistoricalSpectralFinish> spectral;
        std::unique_ptr<skellcore::soundmatch::MatchSparseEcho> echo;
        VoiceWetDucker ducker;
        double rateHz=44100;
        std::array<Biquad,7> bells{};
        std::array<std::array<double,5>,2> energy{};
        std::array<double,5> poles{};
        double env=0,envPole=0,gainDb=0,smooth=0,side=1,trim=1,align=1,limit=0,release=0,guardGain=1;
        static double power(Stereo v) noexcept{return (double(v[0])*v[0]+double(v[1])*v[1])*.5;}
        static double peak(Stereo v) noexcept{return std::max(std::abs(double(v[0])),std::abs(double(v[1])));}
        static double db(double p) noexcept{return 10*std::log10(std::max(p,1e-12));}
        static double coeff(double rate,double ms) noexcept{return -std::expm1(-1000/(rate*ms));}
        static void update(double& e,double p,double a) noexcept{e+=a*(p-e);if(e<1e-30)e=0;}
        bool prepare(double rate,const HistoricalNodeSettings& cfg){
            s=cfg;rateHz=rate;constexpr double centers[]{113.13708498984761,236.64319132398464,494.9747468305833,1058.3005244258363,2529.8221281347037,5656.85424949238,10583.005244258362};
            for(std::size_t i=0;i<bells.size();++i)bells[i].bell(rate,centers[i],.85,s.eq[i]);
            constexpr double times[]{2,10,25,80,250};for(int k=0;k<5;++k)poles[k]=coeff(rate,times[k]);
            envPole=coeff(rate,s.kind==HistoricalNodeKind::curve?s.ms:3);smooth=coeff(rate,s.kind==HistoricalNodeKind::envelope?s.smoothMs:5);
            side=std::pow(10.,s.sideDb/20);trim=std::pow(10.,s.trimDb/20);align=std::pow(10.,s.alignDb/20);
            limit=s.limitDb==0?0:std::pow(10.,s.limitDb/20);release=coeff(rate,60);
            if(s.kind==HistoricalNodeKind::correction){finish=std::make_unique<HistoricalFinish>();if(!finish->prepare(rate,0,s.correction,{},HistoricalModel::resampleFinishCoefficients(s.correction.postEq,rate/44100.)))return false;}
            if(s.kind==HistoricalNodeKind::band){band=std::make_unique<HistoricalBandFinish>();if(!band->prepare(rate,s.band))return false;}
            if(s.kind==HistoricalNodeKind::spectral){spectral=std::make_unique<HistoricalSpectralFinish>();if(!spectral->prepare(rate,s.spectral))return false;}
            if(s.kind==HistoricalNodeKind::echoTail){echo=std::make_unique<skellcore::soundmatch::MatchSparseEcho>();if(rate!=std::floor(rate)||!echo->prepare(int(rate),s.echo))return false;}
            reset();return true;
        }
        void reset() noexcept{energy={};env=gainDb=0;guardGain=1;for(auto& f:bells)f.reset();if(finish)finish->reset();if(band)band->reset();if(spectral)spectral->reset();if(echo){echo->reset();ducker.prepare(rateHz);ducker.set(s.duck>0,float(s.duck),float(s.duckThreshold),float(s.duckRelease),4.f);}}
        void eqWidth(Stereo& y) noexcept {
            double l=y[0],r=y[1];for(std::size_t i=0;i<bells.size();++i)if(std::abs(s.eq[i])>=1e-8){l=bells[i].tick(l,0);r=bells[i].tick(r,1);}
            // Historical stage casts EQ output to float before M/S width.
            y={float(l),float(r)};const double m=(double(y[0])+y[1])*.5,z=(double(y[0])-y[1])*.5*side;y={float(m+z),float(m-z)};
        }
        static void scale(Stereo& y,double g) noexcept{y[0]=float(y[0]*g);y[1]=float(y[1]*g);}
        Stereo process(Stereo dry,Stereo a,Stereo b) noexcept {
            auto y=a;
            switch(s.kind){
                case HistoricalNodeKind::correction:finish->second(dry[0],dry[1],y[0],y[1]);break;
                case HistoricalNodeKind::curve:{
                    update(env,power(y),envPole);const double e=db(env);double target=s.values.front();
                    if(e>=s.knots.back())target=s.values.back();else if(e>s.knots.front())for(std::size_t j=1;j<s.knots.size();++j)if(e<=s.knots[j]){const double t=(e-s.knots[j-1])/(s.knots[j]-s.knots[j-1]);target=s.values[j-1]+t*(s.values[j]-s.values[j-1]);break;}
                    gainDb+=smooth*(target-gainDb);scale(y,std::pow(10.,gainDb/20));eqWidth(y);scale(y,std::pow(std::max(peak(y)/s.threshold,1.),1/s.ratio-1));break;}
                case HistoricalNodeKind::envelope:{
                    const Stereo signals[]{dry,y};double g=0;
                    for(int c=0;c<2;++c){std::array<double,5> v{};for(int k=0;k<5;++k){update(energy[c][k],power(signals[c]),poles[k]);v[k]=db(energy[c][k]);}
                        const double z=std::clamp((v[2]+30)/20,-3.,2.),neg=std::min(0.,z);const double f[]{z,std::clamp((v[0]-v[2])/12,-3.,3.),std::clamp((v[1]-v[3])/12,-3.,3.),std::clamp((v[2]-v[4])/12,-3.,3.),std::max(0.,z),neg*neg};for(int k=0;k<6;++k)g+=s.weights[c*6+k]*f[k];}
                    gainDb+=smooth*(std::clamp(g*s.strength,-6.,6.)-gainDb);scale(y,std::pow(10.,gainDb/20));eqWidth(y);scale(y,std::pow(std::clamp(peak(y)/s.threshold,1.,8.),s.slope));break;}
                case HistoricalNodeKind::blend:{update(env,power(a),envPole);const double w=s.mix*(1-s.guard*std::clamp((std::max(peak(a),2*std::sqrt(std::max(env,1e-12)))/s.threshold-.25)/.75,0.,1.));for(int c=0;c<2;++c)y[c]=float(a[c]+(b[c]-a[c])*w);break;}
                case HistoricalNodeKind::preserve:{scale(b,align);const double w=s.mix*(1-s.guard*std::clamp((std::max(peak(a),peak(b))/s.threshold-.25)/.75,0.,1.));for(int c=0;c<2;++c)y[c]=float(a[c]+(b[c]-a[c])*w);scale(y,std::pow(std::clamp(peak(y)/s.threshold,1.,4.),s.expansion));break;}
                case HistoricalNodeKind::band:y=band->process(dry,y);break;
                case HistoricalNodeKind::spectral:spectral->process(y[0],y[1]);break;
                case HistoricalNodeKind::echoTail:{const auto e=echo->process(dry[0],dry[1]);const float g=s.duck>0?ducker.processGain(dry[0],dry[1]):1.f;y[0]+=g*e[0];y[1]+=g*e[1];break;}
                case HistoricalNodeKind::gain:break;
            }
            scale(y,trim);if(limit>0){const double p=peak(y),target=p>limit?limit/p:1.;guardGain=target<guardGain?target:std::min(target,guardGain+release*(1-guardGain));scale(y,guardGain);}
            if(!std::isfinite(y[0])||!std::isfinite(y[1]))return {};
            return y;
        }
    };
    HistoricalModel root;
    HistoricalWetPrefix wet, postWet;
    std::vector<Node> nodes;
    std::vector<Stereo> dryDelay;
    std::size_t pos=0,filled=0;
    int pdc=0,rootLead=0,rootFilled=0;bool ready=false;
public:
    void setModulation(std::unique_ptr<HistoricalWetModulation> m)noexcept{wet.setModulation(std::move(m));}
    void setPostModulation(std::unique_ptr<HistoricalWetModulation> m)noexcept{postWet.setModulation(std::move(m));}
    bool prepare(double rate,const HistoricalCascadeSettings& s){
        ready=false;if(!validHistoricalCascade(s)||!std::isfinite(rate)||rate<32000||rate>192000||!root.prepare(rate,s.root))return false;
        rootLead=root.latency();if(!wet.prepare(rate,s.wet)||!postWet.prepare(rate,s.postWet)||postWet.latency()!=0)return false;pdc=rootLead+wet.latency();if(pdc<0||pdc*1000>=rate*3)return false;
        nodes.clear();nodes.resize(s.nodes.size());for(std::size_t i=0;i<nodes.size();++i)if(!nodes[i].prepare(rate,s.nodes[i]))return false;
        dryDelay.assign(std::size_t(pdc),{});rootFilled=0;pos=filled=0;ready=true;return true;
    }
    int latency()const noexcept{return ready?pdc:0;}
    void reset() noexcept {if(!ready)return;root.reset();wet.reset();postWet.reset();rootFilled=0;for(auto& n:nodes)n.reset();std::fill(dryDelay.begin(),dryDelay.end(),Stereo{});pos=filled=0;}
    void process(float& l,float& r) noexcept {
        if(!ready)return;
        Stereo dry{std::isfinite(l)?l:0.f,std::isfinite(r)?r:0.f};l=dry[0];r=dry[1];root.process(l,r);
        if(rootFilled<rootLead){++rootFilled;l=r=0;}else{const auto v=wet.process({l,r});l=v[0];r=v[1];}
        if(!dryDelay.empty()){const auto x=dryDelay[pos];dryDelay[pos]=dry;dry=x;if(++pos==dryDelay.size())pos=0;if(filled<dryDelay.size()){++filled;l=r=0;return;}}
        std::array<Stereo,13> y{};y[0]={l,r};for(std::size_t i=0;i<nodes.size();++i){auto& n=nodes[i];y[i+1]=n.process(dry,y[std::size_t(n.s.a)],y[std::size_t(n.s.b)]);}
        const auto output=postWet.process(y[nodes.size()]);l=output[0];r=output[1];
    }
};
}
