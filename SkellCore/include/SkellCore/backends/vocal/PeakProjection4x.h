#pragma once
#include "PeakProjection4xCoefficients.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace skellcore::matched {
// Causal linked projection onto the amplitude constraints of a fixed 4x
// reconstruction FIR. A sample touches only pending oversampled points;
// each of their partial sums starts within bounds and remains within bounds.
// Emitting the base-rate sample immediately adds no lookahead or delay.
// This is not a BS.1770 conformance claim or a guarantee for other kernels.
class PeakProjection4x {
    static constexpr std::size_t count=128, mask=count-1;
    std::array<std::array<double,count>,2> pending{};
    std::size_t write=0;
    double limit=.84,safe=.4;
    std::array<std::array<float,2>,32> samples{};
    std::size_t sampleWrite=0;
    unsigned cooldown=0;
    void remember(float l,float r) noexcept {
        samples[sampleWrite]={l,r};sampleWrite=(sampleWrite+1)&31U;
    }
    void rebuild() noexcept {
        pending={};write=0;
        for(std::size_t lag=20;lag>0;--lag){
            const auto& v=samples[(sampleWrite+32-lag)&31U];
            if(v[0]==0.f&&v[1]==0.f)continue;
            for(std::size_t k=4*lag;k<peakProjection4xKernel.size();++k){
                const double h=peakProjection4xKernel[k];
                pending[0][k-4*lag]+=double(v[0])*h;
                pending[1][k-4*lag]+=double(v[1])*h;
            }
        }
    }
    static double bound(double p,double slope,double cap,double current) noexcept {
        const double projected=p+slope*current;
        if(projected>cap&&slope>0) return std::max(0.,(cap-p)/slope);
        if(projected< -cap&&slope<0) return std::max(0.,(-cap-p)/slope);
        return current;
    }
public:
    bool prepare(double ceilingDb) noexcept {
        if(!std::isfinite(ceilingDb)||ceilingDb< -6||ceilingDb> -1)return false;
        limit=std::pow(10.,ceilingDb/20.)-1e-6;
        std::array<double,4> sums{};
        for(std::size_t k=0;k<peakProjection4xKernel.size();++k)sums[k&3U]+=std::abs(peakProjection4xKernel[k]);
        safe=(limit-1e-6)/(*std::max_element(sums.begin(),sums.end()));
        reset();
        return true;
    }
    void reset() noexcept {pending={};samples={};write=sampleWrite=0;cooldown=0;}
    std::array<float,2> process(float left,float right) noexcept {
        const double x=std::isfinite(left)?std::clamp(double(left),-32.,32.):0.;
        const double y=std::isfinite(right)?std::clamp(double(right),-32.,32.):0.;
        const bool safeInput=std::max(std::abs(x),std::abs(y))<=safe;
        if(cooldown==0){
            // Every still-overlapping sample obeys the phase L1 safe bound.
            // Skip convolution entirely until a sample can break that proof.
            if(safeInput){const float l=float(x),r=float(y);remember(l,r);return {l,r};}
            rebuild();
        }
        cooldown=safeInput?cooldown-1:20;
        double g=1.;
        if(x!=0||y!=0){
            for(std::size_t k=0;k<peakProjection4xKernel.size();++k){
                const auto i=(write+k)&mask;
                const double h=peakProjection4xKernel[k];
                g=bound(pending[0][i],x*h,limit,g);
                g=bound(pending[1][i],y*h,limit,g);
            }
        }
        // Store exactly the rounded output going to the host; damping only
        // when projection fires avoids perturbing the untouched signal.
        if(g<1.)g*=.9999998;
        const float l=float(x*g),r=float(y*g);
        for(std::size_t k=4;k<peakProjection4xKernel.size();++k){
            const auto i=(write+k)&mask;
            const double h=peakProjection4xKernel[k];
            pending[0][i]+=double(l)*h;
            pending[1][i]+=double(r)*h;
        }
        for(std::size_t k=0;k<4;++k){pending[0][(write+k)&mask]=0;pending[1][(write+k)&mask]=0;}
        write=(write+4)&mask;
        remember(l,r);return {l,r};
    }
};
}
