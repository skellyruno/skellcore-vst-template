#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>
namespace skellcore::matched {
// Shared causal convolution bank: one forward FFT per active input basis,
// one inverse per active output, not one pair per matrix path. Direct heads
// preserve zero additional latency. Coefficients are immutable after prepare.
template<std::size_t P> class HistoricalMatrixIR {
    static_assert(P>=16&&(P&(P-1))==0);
    using C=std::complex<float>;
    static constexpr std::size_t N=2*P,B=P+1;
    using Frame=std::array<C,N>;using Half=std::array<C,B>;
    struct Path {std::array<float,P> head{};std::size_t n=0,first=0;std::vector<Half> kernel;};
    struct Input {std::array<float,2*P> history{};std::array<float,P> block{};std::vector<Half> spectra;bool active=false,direct=false;};
    std::array<Path,12> paths{};std::array<Input,6> inputs{};
    std::array<std::array<float,P>,2> tail{},overlap{};
    std::array<bool,2> wet{};
    // Delay-only tiers have at least one whole block of slack. Spread the
    // spectral products across that block, never moving an audible sample.
    struct Job {std::size_t path,partition;};
    std::vector<Job> jobs;
    std::array<Half,2> sum{};
    std::size_t cursor=0;
    bool spread=false;
    std::array<C,N/2> twiddle{};std::array<std::size_t,N> reverse{};Frame frame{};
    std::size_t pos=0,write=0,ring=0,ready=0,depth=0,count=0,initialPhase=0;
    static C mul(C a,C b) noexcept{return {a.real()*b.real()-a.imag()*b.imag(),a.real()*b.imag()+a.imag()*b.real()};}
    void fft(bool inverse) noexcept {
        for(std::size_t i=0;i<N;++i)if(i<reverse[i])std::swap(frame[i],frame[reverse[i]]);
        for(std::size_t len=2;len<=N;len*=2){const auto step=N/len;
            for(std::size_t j=0;j<len/2;++j){auto w=twiddle[j*step];if(inverse)w=std::conj(w);
                for(std::size_t i=j;i<N;i+=len){const auto u=frame[i],v=mul(frame[i+len/2],w);frame[i]=u+v;frame[i+len/2]=u-v;}}}
        if(inverse)for(auto& v:frame)v*=1.f/static_cast<float>(N);
    }
    void accumulate(std::size_t path,std::size_t j,Half& out,std::size_t available) noexcept {
        const auto& p=paths[path];const auto lag=p.first+j;
        if(lag>=available)return;
        const auto& x=inputs[path/2].spectra[ring>=lag?ring-lag:ring+depth-lag];const auto& h=p.kernel[j];
        for(std::size_t q=0;q<B;++q)out[q]+=mul(x[q],h[q]);
    }
    void distribute() noexcept {
        if(!spread||!ready)return;
        // A fixed cumulative schedule avoids bursts when job count is less
        // than the partition length. Order within each output is unchanged.
        const auto end=jobs.size()*(pos+1)/P;
        const auto available=std::min(ready+1,depth);
        while(cursor<end){const auto j=jobs[cursor++];accumulate(j.path,j.partition,sum[j.path%2],available);}
    }
    void forward() noexcept {
        // Pack two real inputs into one complex FFT. Unpack their Hermitian
        // spectra using conjugate symmetry. Odd active input is handled alone.
        std::size_t a=count;
        for(std::size_t k=0;k<=count;++k){
            if(k<count&&inputs[k].spectra.empty())continue;
            if(a==count){a=k;continue;}
            auto& x=inputs[a].spectra[ring];
            if(k==count){for(std::size_t i=0;i<P;++i){frame[i]={inputs[a].block[i],0};frame[i+P]={};}fft(false);std::copy_n(frame.begin(),B,x.begin());break;}
            auto& y=inputs[k].spectra[ring];
            for(std::size_t i=0;i<P;++i){frame[i]={inputs[a].block[i],inputs[k].block[i]};frame[i+P]={};}
            fft(false);
            for(std::size_t q=0;q<B;++q){const auto u=frame[q],v=std::conj(frame[(N-q)%N]);const auto d=u-v;x[q]=(u+v)*.5f;y[q]={d.imag()*.5f,-d.real()*.5f};}
            a=count;
        }
    }
    void finish() noexcept {
        if(!depth)return;
        forward();ready=std::min(ready+1,depth);
        if(!spread){sum={};for(const auto& j:jobs)accumulate(j.path,j.partition,sum[j.path%2],ready);}
        // Two real output spectra packed into one inverse complex transform.
        // The real and imaginary time-domain components are the two channels.
        for(std::size_t q=0;q<B;++q){const auto a=sum[0][q],b=sum[1][q];
            if(q==0||q==P)frame[q]={a.real(),b.real()};
            else {frame[q]={a.real()-b.imag(),a.imag()+b.real()};frame[N-q]={a.real()+b.imag(),-a.imag()+b.real()};}}
        fft(true);
        for(std::size_t i=0;i<P;++i){tail[0][i]=frame[i].real()+overlap[0][i];overlap[0][i]=frame[i+P].real();tail[1][i]=frame[i].imag()+overlap[1][i];overlap[1][i]=frame[i+P].imag();}
        sum={};cursor=0;if(++ring==depth)ring=0;
    }
public:
    void prepare(const std::array<std::vector<float>,12>& ir,std::size_t bases,std::size_t phase=0){
        count=std::min<std::size_t>(bases,6);depth=0;wet={};initialPhase=std::min(phase,P-1);
        constexpr double fftPi=3.14159265358979323846;
        for(std::size_t k=0;k<N/2;++k){const auto angle=-2*fftPi*double(k)/double(N);twiddle[k]={float(std::cos(angle)),float(std::sin(angle))};}
        for(std::size_t i=0;i<N;++i){std::size_t q=i,r=0;for(std::size_t b=N;b>1;b>>=1){r=(r<<1)|(q&1);q>>=1;}reverse[i]=r;}
        for(std::size_t k=0;k<12;++k){auto& p=paths[k];p.head.fill(0);p.n=p.first=0;p.kernel.clear();if(k>=2*count)continue;
            const auto& h=ir[k];auto end=h.size();while(end&&h[end-1]==0.f)--end;if(!end)continue;
            p.n=std::min(P,end);std::copy_n(h.begin(),p.n,p.head.begin());while(p.n&&p.head[p.n-1]==0.f)--p.n;
            if(end<=P)continue;
            const auto n=(end-1)/P;
            while(p.first<n){const auto start=P*(p.first+1);const auto stop=std::min(end,start+P);if(std::any_of(h.begin()+start,h.begin()+stop,[](float v){return v!=0.f;}))break;++p.first;}
            if(p.first==n)continue;
            p.kernel.resize(n-p.first);depth=std::max(depth,n);wet[k%2]=true;
            for(std::size_t j=p.first;j<n;++j){frame.fill({});const auto off=P*(j+1);for(std::size_t i=0;i<std::min(P,end-off);++i)frame[i]={h[off+i],0};fft(false);std::copy_n(frame.begin(),B,p.kernel[j-p.first].begin());}}
        for(std::size_t k=0;k<6;++k){auto& in=inputs[k];const auto& a=paths[2*k];const auto& b=paths[2*k+1];const bool spectral=!a.kernel.empty()||!b.kernel.empty();in.direct=a.n||b.n;in.active=in.direct||spectral;in.spectra.assign(spectral?depth:0,{});}
        jobs.clear();spread=depth!=0;
        for(std::size_t c=0;c<2;++c)for(std::size_t k=0;k<count;++k){const auto path=2*k+c;const auto& p=paths[path];if(!p.kernel.empty()&&p.first==0)spread=false;for(std::size_t j=0;j<p.kernel.size();++j)jobs.push_back({path,j});}
        reset();
    }
    void reset() noexcept {write=ring=ready=0;pos=initialPhase;tail={};overlap={};sum={};cursor=0;for(auto& in:inputs){in.history.fill(0);in.block.fill(0);}}
    std::array<float,2> process(const std::array<float,6>& b) noexcept {
        std::array<float,2> out{};
        for(std::size_t k=0;k<count;++k){auto& in=inputs[k];if(!in.active)continue;const auto v=std::isfinite(b[k])?b[k]:0.f;
            if(!in.spectra.empty())in.block[pos]=v;
            if(!in.direct)continue;
            in.history[write]=in.history[write+P]=v;
            for(std::size_t c=0;c<2;++c){const auto& p=paths[2*k+c];if(!p.n)continue;std::array<float,8> lanes{};std::size_t j=0;
                for(;j+8<=p.n;j+=8)for(std::size_t q=0;q<8;++q)lanes[q]+=p.head[j+q]*in.history[write+j+q];
                float headSum=(lanes[0]+lanes[1])+(lanes[2]+lanes[3])+(lanes[4]+lanes[5])+(lanes[6]+lanes[7]);for(;j<p.n;++j)headSum+=p.head[j]*in.history[write+j];out[c]+=headSum;}}
        distribute();out[0]+=tail[0][pos];out[1]+=tail[1][pos];write=(write+P-1)&(P-1);if(++pos==P){pos=0;finish();}return out;
    }
};
}
