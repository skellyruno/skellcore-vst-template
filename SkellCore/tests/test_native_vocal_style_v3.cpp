#include <SkellCore/backends/vocal/NativeVocalStyleChain.h>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <new>
static bool track=false;static std::size_t allocations=0;
void* operator new(std::size_t n){if(track)++allocations;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
struct Mod {bool prepare(double,const std::array<int,8>& p){return p[0]!=999;}void reset()noexcept{}void process(float*,float*,int)noexcept{}};
struct Room {bool prepare(double,const std::array<int,15>&){return true;}void reset()noexcept{}void process(float* l,float* r,int n)noexcept{for(int i=0;i<n;++i)l[i]=r[i]=0;}};
using Chain=skellcore::matched::NativeVocalStyleChain<Mod,Room>;
int main(){
 for(int rate:{32000,44100,48000,96000,192000}){
  const int n=rate/2;std::vector<float> l(n),r(n);for(int i=0;i<n;++i){l[i]=float(.08*std::sin(i*.13));r[i]=float(.07*std::cos(i*.19));}
  skellcore::matched::VocalStyleSettings s;Chain a,b; if(!a.prepare(rate,s))return 1;auto x=l,y=r;a.process(x.data(),y.data(),n);if(x!=l||y!=r||a.latency()!=0)return 2;
  s.direct.drive=.2;s.direct.deess=.2;s.direct.highpassHz=91;s.direct.bellCount=1;s.direct.bells[0]={1700,.8,2.3};s.direct.compressor.slope=.35;
  s.direct.band.enabled=true;s.direct.band.edgeCount=1;s.direct.band.edges[0]=1700;s.direct.band.strength=.4;s.direct.band.weights[0][1]=.2;
  s.echoMix=.1;s.motionMix=.1;s.wetWidth=1.6;
  s.finish.enabled=true;s.finish.midDb={-2.,1.,2.};s.finish.sideDb={-3.,2.,1.};s.finish.slope={-.3,.2,-.2};
  s.adaptive.enabled=true;s.adaptive.strength=.6;for(auto& row:s.adaptive.weights)row={1,-2,1,1,-1,2,1,.5};
  s.sparseEcho.count=2;s.sparseEcho.rate=44100;s.sparseEcho.lags[1]=22050;
  s.sparseEcho.matrix[0][0]=s.sparseEcho.matrix[1][1]=1.;s.sparseEcho.matrix[4][1]=s.sparseEcho.matrix[5][0]=.2;
  if(!a.prepare(rate,s)||!b.prepare(rate,s)||a.latency()!=20)return 3;
  x=l;y=r;auto u=l,v=r;track=true;
  for(int i=0;i<n;i+=127)if(!a.process(x.data()+i,y.data()+i,std::min(127,n-i)))return 4;
  for(int i=0;i<n;++i)if(!b.process(u.data()+i,v.data()+i,1))return 5;
  track=false;if(allocations||x!=u||y!=v)return 6;
  for(int i=0;i<n;++i)if(!std::isfinite(x[i])||!std::isfinite(y[i]))return 7;
  a.reset();u=l;v=r;a.process(u.data(),v.data(),n);if(x!=u||y!=v)return 8;
  std::printf("%d Hz: exact blocks/reset, 20 samples PDC, finite, no callback C++ allocations\n",rate);
 }
 Chain bad;skellcore::matched::VocalStyleSettings s;s.feedback=.99;if(bad.prepare(44100,s))return 9;s.feedback=.2;s.direct.band.enabled=true;s.direct.band.edgeCount=1;s.direct.band.edges[0]=0;if(bad.prepare(44100,s))return 10;
 s.direct.band.enabled=false;s.sparseEcho.count=1;s.sparseEcho.matrix[0][0]=9;if(bad.prepare(44100,s))return 11;
 std::puts("PASS shared native vocal chain with v3 adaptive transfer");
}
