#include <SkellCore/intelligence/MatchStereoFinish.h>
#include <cstdlib>
#include <limits>
#define CHECK(c) do { if(!(c))return EXIT_FAILURE; } while(false)
using Finish=skellcore::soundmatch::MatchStereoFinish;
int main(){
    for(int rate:{32000,44100,48000,96000,192000}){
        Finish f;CHECK(f.prepare(rate,1.,1.));CHECK(f.process(.3f,-.1f)[0]==.3f);CHECK(f.process(.3f,-.1f)[1]==-.1f);
        CHECK(f.prepare(rate,2.,2.));auto x=f.process(.2f,-.2f);CHECK(std::abs(x[0]-.4f)<1e-7f&&std::abs(x[1]+.4f)<1e-7f);
        CHECK(f.prepare(rate,.5,2.));CHECK(f.process(.2f,.2f)[0]==.2f);auto y=f.process(.2f,-.2f);CHECK(std::isfinite(y[0]));CHECK(std::abs(y[0]+y[1])<1e-7f);
        f.reset();CHECK(f.process(0,0)[0]==0.f);CHECK(f.process(.2f,-.2f)==y);
        CHECK(!f.prepare(rate,0.,1.));CHECK(!f.prepare(rate,1.,std::numeric_limits<double>::quiet_NaN()));f.reset();CHECK(f.process(.2f,-.2f)==y);
        auto bad=f.process(std::numeric_limits<float>::infinity(),0);CHECK(std::isfinite(bad[0])&&std::isfinite(bad[1]));
    }
    Finish f;CHECK(!f.prepare(0,1.,1.));CHECK(Finish::latencySamples()==0);
}
