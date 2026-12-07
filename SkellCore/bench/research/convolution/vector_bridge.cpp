#include "PipelinedStereoIR.h"
#include "VectorStereoIR.h"
#include "ResampleIR.h"
extern "C" int render_ir(const double* x,double* y,unsigned frames,const double* h,unsigned taps,int fast) noexcept {
    if(!x||!y||!h||!frames||frames>1920000||!taps||taps>1920000)return 0;
    try{std::vector<skell::research::Tap> ir(taps);for(unsigned i=0;i<taps;++i)for(unsigned c=0;c<4;++c)ir[i][c]=h[4*i+c];
        if(fast){skellcore::experimental::convolution::VectorStereoIR<64,true> e(ir);for(unsigned i=0;i<frames;++i){auto a=e.tick({x[2*i],x[2*i+1]});y[2*i]=a[0];y[2*i+1]=a[1];}}
        else {skellcore::experimental::convolution::PipelinedStereoIR e(ir);for(unsigned i=0;i<frames;++i){auto a=e.tick({x[2*i],x[2*i+1]});y[2*i]=a[0];y[2*i+1]=a[1];}}return 1;
    }catch(...){return 0;}
}

extern "C" unsigned resample_ir(const double* h,unsigned n,unsigned from,unsigned to,double* out,unsigned capacity) noexcept {
    if(!h||!out||!n||n>1920000)return 0;
    try{std::vector<skell::research::Tap> ir(n);for(unsigned i=0;i<n;++i)for(unsigned c=0;c<4;++c)ir[i][c]=h[4*i+c];auto r=skellcore::experimental::convolution::resampleIR(ir,from,to);if(r.taps.size()>capacity)return 0;for(unsigned i=0;i<r.taps.size();++i)for(unsigned c=0;c<4;++c)out[4*i+c]=r.taps[i][c];return static_cast<unsigned>(r.taps.size());}catch(...){return 0;}
}
