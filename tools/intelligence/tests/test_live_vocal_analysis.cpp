#include <SkellCore/intelligence/LiveVocalAnalysis.h>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <chrono>
using skellcore::intelligence::LiveVocalAnalysis;
int main(){
    int checks=0;auto check=[&](bool ok){if(!ok){std::cerr<<"failed "<<checks+1<<'\n';std::exit(1);}++checks;};
    LiveVocalAnalysis meter;
    for(int rate:{16000,44100,48000,96000,192000}){
        meter.prepare(rate);meter.request();check(!meter.snapshot().valid);
        std::vector<float> l(rate/2),r(rate/2);
        for(size_t i=0;i<l.size();++i)l[i]=r[i]=.1f*std::sin(6.283185307179586*300.*i/rate);
        const auto original=l;
        for(size_t i=0;i<l.size();i+=127)meter.push(l.data()+i,r.data()+i,(int)std::min(size_t(127),l.size()-i));
        auto x=meter.snapshot();check(x.valid);check(std::abs(x.rmsDb+23.0103f)<.1f);check(std::abs(x.peakDb+20.f)<.05f);check(x.correlation>.999f&&x.sideFraction<.001f);check(l==original);
        for(auto& a:r)a=-a;
        meter.request();check(!meter.snapshot().valid);meter.push(l.data(),r.data(),(int)l.size());auto y=meter.snapshot();check(y.valid&&y.correlation<-.999f&&y.sideFraction>.999f);check(std::abs(y.bands[1]-x.bands[1])<.001f);
        for(size_t i=0;i<l.size();++i)l[i]=.1f*std::sin(6.283185307179586*6500.*i/rate);
        meter.request();meter.push(l.data(),nullptr,(int)l.size());auto z=meter.snapshot();check(z.valid&&z.bands[4]>x.bands[4]);
        std::fill(l.begin(),l.end(),0.f);meter.push(l.data(),nullptr,(int)l.size());check(!meter.snapshot().valid);
        meter.stop();check(!meter.snapshot().valid);
    }
    meter.prepare(48000);meter.request();std::vector<float> l(24000,.1f);l[0]=NAN;meter.push(l.data(),nullptr,(int)l.size());check(!meter.snapshot().valid);
    std::fill(l.begin(),l.end(),.1f);meter.push(l.data(),nullptr,(int)l.size());check(meter.snapshot().valid);
    const auto begin=std::chrono::steady_clock::now();for(int i=0;i<20;++i)meter.push(l.data(),l.data(),(int)l.size());
    const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
    std::cout<<checks<<" live analyzer assertions passed; 10s 48k stereo processed in "<<ms<<" ms\n";
}
