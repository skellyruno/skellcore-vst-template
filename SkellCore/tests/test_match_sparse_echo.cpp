#include <SkellCore/intelligence/MatchSparseEcho.h>
#include <cstdlib>
#include <cstring>
#include <limits>
#define CHECK(c) do { if(!(c)) return EXIT_FAILURE; } while(false)
using Echo=skellcore::soundmatch::MatchSparseEcho;
int main(){
    for(int rate:{32000,44100,48000,96000,192000}){
        Echo e;Echo::Recipe r;r.count=2;r.lags[1]=441;r.matrix[0][0]=1.;r.matrix[1][1]=1.;r.matrix[4][1]=.3;
        CHECK(e.prepare(rate,r));CHECK(e.historyFrames()==std::size_t(rate/100+1));
        for(int i=0;i<=rate/100+1;++i){const auto y=e.process(i==0?1.f:0.f,0.f);CHECK(y[0]==(i==0?1.f:0.f));CHECK(y[1]==(i==rate/100?.3f:0.f));}
        e.reset();CHECK(e.process(0,0)[1]==0.f);
        auto invalid=r;invalid.lags[1]=0;CHECK(!e.prepare(rate,invalid));CHECK(e.process(1,0)[0]==1.f);
        invalid=r;invalid.matrix[0][0]=std::numeric_limits<double>::quiet_NaN();CHECK(!e.prepare(rate,invalid));
        CHECK(e.process(std::numeric_limits<float>::quiet_NaN(),0)[0]==0.f);
        invalid=r;invalid.lags[1]=1000000;CHECK(!e.prepare(rate,invalid));
        invalid=r;invalid.count=7;CHECK(!e.prepare(rate,invalid));
        CHECK(!e.prepare(0,r));
    }
    // A reset must hide every stale tap until that frame has actually been written.
    for(int rate:{32000,44100,48000,88200,96000,192000}){
        Echo used,fresh;Echo::Recipe longEcho;longEcho.count=3;longEcho.lags={0,137,97020};
        longEcho.matrix[0][0]=1.;longEcho.matrix[1][1]=1.;longEcho.matrix[4][0]=.3;longEcho.matrix[8][1]=-.4;
        CHECK(used.prepare(rate,longEcho));CHECK(fresh.prepare(rate,longEcho));
        const auto n=used.historyFrames();
        for(std::size_t i=0;i<n+17;++i)used.process(.3f,-.2f);
        used.reset();
        for(std::size_t i=0;i<2*n+19;++i){
            const float l=i%91==0?.25f:-0.f,r=i%53==0?-.2f:0.f;
            const auto a=used.process(l,r),b=fresh.process(l,r);
            CHECK(std::memcmp(a.data(),b.data(),sizeof(a))==0);
        }
    }
    Echo e;Echo::Recipe r;r.count=1;r.matrix[2][0]=1.;CHECK(e.prepare(44100,r));const auto x=e.process(1,0);CHECK(x[0]>0&&x[0]<.5f);const auto y=e.process(0,0);CHECK(y[0]>x[0]);
    Echo::Recipe tie;tie.rate=64000;tie.count=2;tie.lags[1]=5;tie.matrix[4][0]=1;CHECK(e.prepare(32000,tie));CHECK(e.historyFrames()==3);CHECK(e.process(1,0)[0]==0);CHECK(e.process(0,0)[0]==0);CHECK(e.process(0,0)[0]==1);
}
