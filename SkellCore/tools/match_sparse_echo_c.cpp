#include <SkellCore/intelligence/MatchSparseEcho.h>
#if defined(_WIN32)
#define SKELL_EXPORT __declspec(dllexport)
#else
#define SKELL_EXPORT __attribute__((visibility("default")))
#endif
extern "C" SKELL_EXPORT int skell_sparse_echo(const float* input,float* output,std::size_t frames,int rate,int recipeRate,const int* lags,std::size_t count,const double* matrix) noexcept {
    using Echo=skellcore::soundmatch::MatchSparseEcho;
    if(!input||!output||!lags||!matrix||!frames||count<1||count>6)return 0;
    try{
        Echo::Recipe r;r.rate=recipeRate;r.count=count;
        for(std::size_t i=0;i<count;++i){r.lags[i]=lags[i];for(std::size_t k=0;k<4;++k)for(std::size_t ch=0;ch<2;++ch)r.matrix[i*4+k][ch]=matrix[i*8+k*2+ch];}
        Echo echo;if(!echo.prepare(rate,r))return 0;
        for(std::size_t i=0;i<frames;++i){auto y=echo.process(input[2*i],input[2*i+1]);output[2*i]=y[0];output[2*i+1]=y[1];}
        return 1;
    }catch(...){return 0;}
}

#include <SkellCore/intelligence/MatchStereoFinish.h>
extern "C" SKELL_EXPORT int skell_stereo_finish(const float* input,float* output,std::size_t frames,int rate,double low,double high) noexcept {
    if(!input||!output||!frames)return 0;
    skellcore::soundmatch::MatchStereoFinish finish;if(!finish.prepare(rate,low,high))return 0;
    for(std::size_t i=0;i<frames;++i){auto v=finish.process(input[2*i],input[2*i+1]);output[2*i]=v[0];output[2*i+1]=v[1];}
    return 1;
}
