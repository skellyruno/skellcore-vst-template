#include "ResampleIR.h"
#include <cassert>
#include <complex>
#include <iostream>
#include <limits>
using namespace skellcore::experimental::convolution;
static std::complex<double> response(const Impulse& x,unsigned fs,double hz,unsigned c){std::complex<double> y{};for(std::size_t i=0;i<x.size();++i)y+=x[i][c]*std::polar(1.,-6.283185307179586*hz*i/fs);return y;}
int main(){
    for(unsigned from:{44100u,48000u,96000u,192000u})for(unsigned to:{44100u,48000u,96000u,192000u}){
        Impulse ir(from/20);ir[from/100]={.4,-.1,.2,.5};ir[from/50]={-.13,.03,.08,.1};auto r=resampleIR(ir,from,to);assert(r.sourceRate==from&&r.targetRate==to);if(from==to){assert(r.taps==ir);continue;}assert(r.preOriginEnergyFraction==0.);assert(r.filterTailFrames>0);
        for(unsigned c=0;c<4;++c)for(double hz:{0.,100.,1000.,5000.,10000.})assert(std::abs(response(ir,from,hz,c)-response(r.taps,to,hz,c))<3.e-5);
        unsigned peak=0;for(unsigned i=1;i<r.taps.size();++i)if(std::abs(r.taps[i][3])>std::abs(r.taps[peak][3]))peak=i;assert(std::abs(double(peak)/to-.01)<1./to);
    }
    Impulse x(4800);for(unsigned i=480;i<4320;++i){const double t=double(i-480)/3840.;x[i][0]=std::sin(6.283185307179586*18000*i/48000)*std::pow(std::sin(3.141592653589793*t),2);}
    auto y=resampleIR(x,48000,22050);double rms=0.;for(const auto& t:y.taps)rms+=t[0]*t[0];assert(std::sqrt(rms/y.taps.size())<1.e-5);
    Impulse bad(64);bad[0]={1,0,0,1};try{resampleIR(bad,48000,96000);assert(false);}catch(const std::invalid_argument&){}
    Impulse quiet(4800);quiet[0][1]=1.e-8;quiet[480][0]=1.;try{resampleIR(quiet,48000,96000);assert(false);}catch(const std::invalid_argument&){}
    bad[0][0]=std::numeric_limits<double>::infinity();try{resampleIR(bad,48000,48000);assert(false);}catch(const std::invalid_argument&){}
    try{resampleIR(Impulse(1000000),8000,192000);assert(false);}catch(const std::invalid_argument&){}
    std::cout<<"16 rate pairs, signed routes, onset, DC, band response, anti-alias and rejection passed\n";
}
