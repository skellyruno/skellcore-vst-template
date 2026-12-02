#include <SkellCore/intelligence/LiveVocalAnalysis.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>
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
        auto x=meter.snapshot();check(x.valid);check(std::abs(x.rmsDb+23.0103f)<.1f);check(std::abs(x.peakDb+20.f)<.05f);check(x.correlation>.999f&&x.sideFraction<.001f);check(l==original);check(x.endFrame==l.size());
        for(auto& a:r)a=-a;
        meter.request();check(!meter.snapshot().valid);meter.push(l.data(),r.data(),(int)l.size());auto y=meter.snapshot();check(y.valid&&y.correlation<-.999f&&y.sideFraction>.999f);check(std::abs(y.bands[1]-x.bands[1])<.001f);check(y.request!=x.request);
        for(size_t i=0;i<l.size();++i)l[i]=.1f*std::sin(6.283185307179586*6500.*i/rate);
        meter.request();meter.push(l.data(),nullptr,(int)l.size());auto z=meter.snapshot();check(z.valid&&z.bands[4]>x.bands[4]);
        std::fill(l.begin(),l.end(),0.f);meter.push(l.data(),nullptr,(int)l.size());check(!meter.snapshot().valid);
        meter.stop();check(!meter.snapshot().valid);
    }
    meter.prepare(48000);meter.request();std::vector<float> l(24000,.1f);l[0]=NAN;meter.push(l.data(),nullptr,(int)l.size());check(!meter.snapshot().valid);
    std::fill(l.begin(),l.end(),.1f);meter.push(l.data(),nullptr,(int)l.size());check(meter.snapshot().valid);
    meter.prepare(48000);check(!meter.snapshot().valid);meter.request();
    // One quiet frame with a peak must still count in the published window.
    std::fill(l.begin(),l.end(),.01f);l[0]=.9f;meter.push(l.data(),nullptr,(int)l.size());check(meter.snapshot().peakDb>-.95f);
    meter.request();std::fill(l.begin(),l.end(),.1f);for(size_t i=0;i<l.size()/2;++i)l[i]=.01f;meter.push(l.data(),nullptr,(int)l.size());check(meter.snapshot().dynamicDb>=19.f&&meter.snapshot().dynamicDb<=21.f);
    meter.request();std::atomic<bool> done{false};std::atomic<unsigned> bad{0};std::vector<float> r(l.size());
    std::thread reader([&]{while(!done.load()){auto m=meter.snapshot();if(m.valid&&(!std::isfinite(m.rmsDb)||std::abs(m.crestDb-(m.peakDb-m.rmsDb))>.001f||std::abs(m.correlation)>1.f))++bad;}});
    auto begin=std::chrono::steady_clock::now();for(int i=0;i<20;++i)meter.push(l.data(),l.data(),(int)l.size());
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();done.store(true);reader.join();check(bad.load()==0);check(meter.snapshot().endFrame==480000);
    std::cout<<checks<<" assertions passed; 10s 48k stereo, concurrent reader: "<<ms<<" ms\n";
}
