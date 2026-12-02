#include <SkellCore/backends/vocal/NativeVocalStyleChain.h>
#if defined(_WIN32)
#define API extern "C" __declspec(dllexport)
#else
#define API extern "C" __attribute__((visibility("default")))
#endif
// Bounded frozen parameter transport for offline parity tests. No JSON or file I/O.
API int skell_matched_bandpass(int rate,double high,double* out){
    if(!out||rate<32000||rate>192000||!skellcore::matched::in(high,1000,std::min(12000.,rate*.45)))return 0;
    const auto sos=skellcore::matched::sendBandpass(rate,high);int k=0;for(const auto& row:sos)for(double v:row)out[k++]=v;return 1;
}
// Five direct scalars, bell/post counts, eight compressor values, 2x8x3 bells,
// four model controls, eight edges, 9x7 weights: exactly 138 doubles.
API int skell_matched_direct(float* l,float* r,int n,int rate,int block,const double* p,int count){
 using namespace skellcore::matched;
 if(!l||!r||l==r||n<1||n>10000000||block<1||block>8192||!p||count!=138)return -1;
 for(int i=0;i<count;++i)if(!std::isfinite(p[i]))return -1;
 int k=0;DirectSettings s;s.highpassHz=p[k++];s.inputDb=p[k++];s.preCompDb=p[k++];s.deess=p[k++];s.drive=p[k++];
 if(!in(p[k],0,8)||p[k]!=std::floor(p[k])||!in(p[k+1],0,8)||p[k+1]!=std::floor(p[k+1]))return -1;
 s.bellCount=int(p[k++]);s.postCount=int(p[k++]);
 s.compressor.fastMs=p[k++];s.compressor.slowMs=p[k++];s.compressor.threshold=p[k++];s.compressor.slope=p[k++];s.compressor.knee=p[k++];s.compressor.peakMix=p[k++];s.compressor.wet=p[k++];s.compressor.makeup=p[k++];
 for(auto& b:s.bells){b.hz=p[k++];b.q=p[k++];b.db=p[k++];}for(auto& b:s.post){b.hz=p[k++];b.q=p[k++];b.db=p[k++];}
 if(!in(p[k],0,1)||p[k]!=std::floor(p[k])||!in(p[k+1],0,8)||p[k+1]!=std::floor(p[k+1]))return -1;
 s.band.enabled=p[k++]!=0;s.band.edgeCount=int(p[k++]);s.band.scale=p[k++];s.band.strength=p[k++];
 for(auto& e:s.band.edges){if(!in(p[k],0,18000)||p[k]!=std::floor(p[k]))return -1;e=int(p[k++]);}for(auto& w:s.band.weights)for(auto& v:w)v=p[k++];
 VocalDirect processor;if(!processor.prepare(rate,s))return -1;
 for(int at=0;at<n;at+=block)for(int i=at;i<std::min(n,at+block);++i)processor.process(l[i],r[i]);
 return processor.latency();
}
