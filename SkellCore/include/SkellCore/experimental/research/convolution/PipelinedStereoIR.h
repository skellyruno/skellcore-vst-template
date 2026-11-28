#pragma once
#include "NativeStereoIR.h"
#include <memory>
namespace skellcore::experimental::convolution {
// Four-block pipeline: capture, forward FFT, convolution, inverse FFT.
// Each FFT and spectral dot product is divided across the entire block.
// No callback allocation; coefficients prepared off-thread.
class PipelinedTier {
    struct C {
        double re=0.,im=0.;
        C()=default;C(double a,double b=0.):re(a),im(b){}
        double real()const noexcept{return re;}double imag()const noexcept{return im;}
        C conj()const noexcept{return {re,-im};}
        C operator+(C v)const noexcept{return {re+v.re,im+v.im};}
        C operator-(C v)const noexcept{return {re-v.re,im-v.im};}
        C operator*(C v)const noexcept{return {re*v.re-im*v.im,re*v.im+im*v.re};}
        C operator*(double v)const noexcept{return {re*v,im*v};}
        C operator/(double v)const noexcept{return {re/v,im/v};}
        C& operator+=(C v)noexcept{re+=v.re;im+=v.im;return *this;}
    };
    using S=skell::research::Stereo;
    using T=skell::research::Tap;
    struct Pair { C l{},r{}; };
    using Matrix=std::array<C,4>;
    struct Job {
        std::vector<C> work;
        std::size_t loaded=0,len=2,base=0,j=0,written=0,stride=0;
        explicit Job(std::size_t n):work(n){reset();}
        void reset() noexcept {loaded=base=j=written=0;len=2;stride=work.size()/2;}
    };
    const std::size_t b,n,f,p,slots,budget;
    const double invN;
    std::vector<std::size_t> rev;
    std::vector<C> roots;
    std::vector<Matrix> h;
    std::vector<Pair> x;
    std::vector<unsigned char> valid;
    std::vector<Pair> sum,inverseInput;
    std::vector<S> capture,forwardInput,ready,nextReady,overlap;
    Job forward,inverse;
    std::size_t fill=0,block=0,writeSlot=0,macSlot=0,bin=0;
    bool started=false;
    bool captured=false,forwardActive=false,inverseActive=false;
    std::size_t macCount=0;
    static std::size_t log2(std::size_t v) noexcept {std::size_t k=0;while(v>1){v>>=1;++k;}return k;}
    template<bool Inv,class Load,class Store>
    void advance(Job& job,Load load,Store store,std::size_t count) noexcept {
        std::size_t left=budget+(!Inv&&fill==b-1?1:0);
        while(left&&job.loaded<n){const auto i=job.loaded++;job.work[rev[i]]=load(i);--left;}
        while(left&&job.len<=n){
            const auto half=job.len/2;
            const auto count=std::min(left,half-job.j);
            auto* a=job.work.data()+job.base+job.j;auto* z=a+half;
            auto rootIndex=job.j*job.stride;
            for(std::size_t k=0;k<count;++k){const auto root=roots[rootIndex];const auto u=a[k],v=z[k]*(Inv?root.conj():root);a[k]=u+v;z[k]=u-v;rootIndex+=job.stride;}
            job.j+=count;left-=count;
            if(job.j==half){job.j=0;job.base+=job.len;if(job.base==n){job.base=0;job.len*=2;job.stride/=2;}}
        }
        while(left&&job.written<count){store(job.written++);--left;}
    }
    void forwardTick() noexcept {
        advance<false>(forward,[this](std::size_t i){return i<b?C(forwardInput[i][0],forwardInput[i][1]):C{};},[this](std::size_t i){
            const auto a=forward.work[i],c=forward.work[i?n-i:0].conj();
            x[i*slots+writeSlot]={(a+c)*.5,(a-c)*C(0.,-.5)};
        },f);
    }
    void macTick() noexcept {
        // Bin-major layout: contiguous matrix partitions, input history ring.
        const auto end=std::min(f,bin+1+(fill==b-1?1:0));
        for(;bin<end;++bin){Pair v{};auto s=macSlot;const auto* a=h.data()+bin*p;const auto* z=x.data()+bin*slots;
            if(macCount==p){for(std::size_t k=0;k<p;++k){const auto& m=a[k];const auto& t=z[s];v.l+=m[0]*t.l+m[1]*t.r;v.r+=m[2]*t.l+m[3]*t.r;s=s?s-1:slots-1;}}
            else {for(std::size_t k=0;k<p;++k){if(valid[s]){const auto& m=a[k];const auto& t=z[s];v.l+=m[0]*t.l+m[1]*t.r;v.r+=m[2]*t.l+m[3]*t.r;}s=s?s-1:slots-1;}}
            sum[bin]=v;
        }
    }
    void inverseTick() noexcept {
        advance<true>(inverse,[this](std::size_t i){const auto& q=inverseInput[i<=b?i:n-i];const auto l=i<=b?q.l:q.l.conj(),r=i<=b?q.r:q.r.conj();return l+C(-r.imag(),r.real());},[this](std::size_t i){
            const auto a=inverse.work[i]*invN,z=inverse.work[i+b]*invN;
            nextReady[i]={a.real()+overlap[i][0],a.imag()+overlap[i][1]};overlap[i]={z.real(),z.imag()};
        },b);
    }
public:
    PipelinedTier(const std::vector<T>& ir,std::size_t start,std::size_t end,std::size_t size)
        :b(size),n(2*b),f(b+1),p((end-start+b-1)/b),slots(p+1),budget(log2(n)+3),invN(1./double(n)),rev(n),roots(b),h(f*p),x(f*slots),valid(slots),sum(f),inverseInput(f),capture(b),forwardInput(b),ready(b),nextReady(b),overlap(b),forward(n),inverse(n){
        for(std::size_t i=1;i<n;++i)rev[i]=(rev[i/2]/2)+(i%2)*b;
        for(std::size_t i=0;i<b;++i){const auto t=-2*std::acos(-1.)*double(i)/double(n);roots[i]={std::cos(t),std::sin(t)};}
        skell::research::FFT fft(n);std::vector<skell::research::Complex> work(n);
        for(std::size_t k=0;k<p;++k)for(unsigned route=0;route<4;++route){
            std::fill(work.begin(),work.end(),skell::research::Complex{});for(std::size_t j=0;j<b&&start+k*b+j<end;++j)work[j]=ir[start+k*b+j][route];
            fft.run(work.data(),false);for(std::size_t j=0;j<f;++j)h[j*p+k][route]={work[j].real(),work[j].imag()};
        }
    }
    S tick(S s) noexcept {
        const auto out=ready[fill];capture[fill]=s;captured=captured||s[0]!=0.||s[1]!=0.;
        if(forwardActive)forwardTick();
        if(macCount)macTick();
        if(inverseActive)inverseTick();else {nextReady[fill]=overlap[fill];overlap[fill]={};}
        if(++fill==b){fill=0;capture.swap(forwardInput);sum.swap(inverseInput);ready.swap(nextReady);
            // Each stage finishes before the corresponding buffers are exchanged.
            macSlot=writeSlot;writeSlot=block;block=(block+1)%slots;
            inverseActive=macCount!=0;forwardActive=captured;captured=false;
            valid[writeSlot]=static_cast<unsigned char>(forwardActive);
            macCount=0;if(started)for(std::size_t k=0,i=macSlot;k<p;++k){macCount+=valid[i];i=i?i-1:slots-1;}started=true;
            forward.reset();inverse.reset();bin=0;
        }
        return out;
    }
};
class PipelinedStereoIR {
public:
    using Frame=skell::research::Stereo;
    using Tap=skell::research::Tap;
    static constexpr unsigned bufferingLatency=0;
    static std::size_t drainFrames(std::size_t taps) noexcept {
        std::size_t b=16;while(b<65536&&taps>32*b)b*=8;const auto partitions=(taps>4*b?(taps-4*b+b-1)/b:0);
        return partitions?(partitions+5)*b-taps:0;
    }
    explicit PipelinedStereoIR(const std::vector<Tap>& ir){
        if(ir.empty()||ir.size()>1920000)throw std::invalid_argument("IR length");
        for(auto t:ir)for(auto v:t)if(!std::isfinite(v)||std::abs(v)>64.)throw std::invalid_argument("IR samples");
        for(std::size_t i=0;i<std::min<std::size_t>(64,ir.size());++i)if(ir[i]!=Tap{})head.emplace_back(i,ir[i]);
        for(std::size_t b=16,begin=64;begin<ir.size();b*=8,begin=4*b){
            const auto end=std::min(ir.size(),b>=65536?ir.size():32*b);
            bool any=false;for(std::size_t i=begin;i<end&&!any;++i)any=ir[i]!=Tap{};
            if(any)tiers.emplace_back(std::make_unique<PipelinedTier>(ir,begin,end,b));
        }
    }
    Frame tick(Frame s) noexcept {
        for(auto& v:s)if(!std::isfinite(v)||std::abs(v)>64.)v=0.;
        hist[pos]=s;Frame out{};
        for(const auto& entry:head){const auto& t=entry.second;const auto& a=hist[(pos+64-entry.first)%64];out[0]+=t[0]*a[0]+t[1]*a[1];out[1]+=t[2]*a[0]+t[3]*a[1];}
        pos=(pos+1)%64;
        for(auto& tier:tiers){const auto v=tier->tick(s);out[0]+=v[0];out[1]+=v[1];}return out;
    }
    void process(const Frame* in,Frame* out,std::size_t count) noexcept {for(std::size_t i=0;i<count;++i)out[i]=tick(in[i]);}
private:
    std::vector<std::pair<std::size_t,Tap>> head;
    std::array<Frame,64> hist{};std::size_t pos=0;
    std::vector<std::unique_ptr<PipelinedTier>> tiers;
};
}
