#pragma once
#include "PreparedIRBank.h"
#include <cstdint>

namespace skellcore::experimental::convolution {
// Off-thread transfer-function resampling, not ordinary waveform gain matching.
// The 1/ratio scale preserves the discrete FIR DC gain in the retained band.
// Time origin is not moved; significant pre-origin filter ringing is rejected.
struct ResampledIR {
    Impulse taps;
    unsigned sourceRate=0,targetRate=0;
    std::size_t filterTailFrames=0;
    double preOriginEnergyFraction=0.; // maximum per-route fraction
};
inline ResampledIR resampleIR(const Impulse& ir,unsigned source,unsigned target) {
    constexpr std::size_t limit=PreparedIRBank::maxTotalTaps;
    if(source<8000||source>192000||target<8000||target>192000||ir.empty()||ir.size()>limit)throw std::invalid_argument("IR resample configuration");
    for(const auto& t:ir)for(double v:t)if(!std::isfinite(v)||std::abs(v)>64.)throw std::invalid_argument("IR samples");
    if(source==target)return {ir,source,target,0,0.};
    const double ratio=double(target)/source;
    const double cutoff=.94*std::min(1.,ratio);
    const int radius=static_cast<int>(std::ceil(48./cutoff));
    const unsigned phases=256;
    const unsigned stride=unsigned(2*radius+1);
    constexpr double pi=3.1415926535897932384626433832795;
    const auto base=static_cast<std::size_t>((std::uint64_t(ir.size())*target+source-1)/source);
    const auto count=static_cast<std::size_t>((std::uint64_t(ir.size()+radius)*target+source-1)/source);
    if(count>limit)throw std::invalid_argument("resampled IR length exceeds budget");
    std::vector<double> kernel((phases+1)*stride);
    for(unsigned p=0;p<=phases;++p){
        const double frac=double(p)/phases;double sum=0.;
        for(int k=-radius;k<=radius;++k){const double d=k-frac;double w=0.;
            if(std::abs(d)<radius){const double t=pi*d/radius;const double sinc=std::abs(d)<1.e-14?cutoff:std::sin(pi*cutoff*d)/(pi*d);w=sinc*(.42+.5*std::cos(t)+.08*std::cos(2*t));}
            kernel[p*stride+unsigned(k+radius)]=w;sum+=w;
        }
        // Normalize the interpolation kernel, not the response or output loudness.
        for(unsigned k=0;k<stride;++k)kernel[p*stride+k]/=sum*ratio;
    }
    auto evaluate=[&](std::int64_t out){
        const std::int64_t numerator=out*std::int64_t(source);
        std::int64_t center=numerator/std::int64_t(target),rem=numerator%std::int64_t(target);
        if(rem<0){rem+=target;--center;}
        const double phase=double(rem)*phases/target;const unsigned p=std::min(phases-1,static_cast<unsigned>(phase));const double f=phase-p;
        const auto* a=kernel.data()+p*stride;const auto* b=a+stride;IRTap y{};
        const int lo=static_cast<int>(std::max<std::int64_t>(-radius,-center));
        const int hi=static_cast<int>(std::min<std::int64_t>(radius,std::int64_t(ir.size())-1-center));
        for(int k=lo;k<=hi;++k){const unsigned j=unsigned(k+radius);const double w=a[j]+f*(b[j]-a[j]);const auto& x=ir[std::size_t(center+k)];for(unsigned c=0;c<4;++c)y[c]+=w*x[c];}
        return y;
    };
    const auto before=static_cast<std::int64_t>(std::ceil(radius*ratio));
    IRTap pre{},energy{};
    for(auto i=-before;i<0;++i){const auto y=evaluate(i);for(unsigned c=0;c<4;++c)pre[c]+=y[c]*y[c];}
    ResampledIR result{Impulse(count),source,target,count-base,0.};
    for(std::size_t i=0;i<count;++i){auto y=evaluate(static_cast<std::int64_t>(i));for(unsigned c=0;c<4;++c){const double v=y[c];if(!std::isfinite(v)||std::abs(v)>64.)throw std::invalid_argument("resampled IR exceeds bounds");energy[c]+=v*v;}result.taps[i]=y;}
    for(unsigned c=0;c<4;++c)if(pre[c]+energy[c]>0.)result.preOriginEnergyFraction=std::max(result.preOriginEnergyFraction,pre[c]/(pre[c]+energy[c]));
    if(result.preOriginEnergyFraction>1.e-6)throw std::invalid_argument("IR resampling would discard pre-origin energy; use a padded source IR");
    return result;
}
}
