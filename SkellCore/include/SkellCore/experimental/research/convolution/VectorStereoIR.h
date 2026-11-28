#pragma once
#include "NativeStereoIR.h"
#include <memory>
#include <cstring>
#if defined(_M_X64) || defined(__x86_64__)
#include <emmintrin.h>
#define SKELL_IR_VECTOR_SSE2 1
#endif
#if (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__) && !defined(_MSC_VER)
#include <immintrin.h>
#define SKELL_IR_VECTOR_AVX2 1
#endif
namespace skellcore::experimental::convolution {
// Four-block pipeline: capture, forward FFT, convolution, inverse FFT.
// Each FFT and spectral dot product is divided across the entire block.
// No callback allocation; coefficients prepared off-thread.
template<unsigned Group,bool AllowVector,bool ForceSSE2> class VectorTier {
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
    const std::size_t b,n,f,p,slots,budget,group;
    const double invN;
public:
    // Shared immutable FFT roots, permutation and route spectra. Prepared off-thread.
    struct Plan {
        const std::size_t b,n,f,p;
        std::vector<std::size_t> rev;
        std::vector<C> roots;
        std::vector<Matrix> h;
        Plan(const std::vector<T>& ir,std::size_t start,std::size_t end,std::size_t size)
            :b(size),n(2*b),f(b+1),p((end-start+b-1)/b),rev(n),roots(b),h(f*p){
            for(std::size_t i=1;i<n;++i)rev[i]=(rev[i/2]/2)+(i%2)*b;
            for(std::size_t i=0;i<b;++i){const auto t=-2*std::acos(-1.)*double(i)/double(n);roots[i]={std::cos(t),std::sin(t)};}
            skell::research::FFT fft(n);std::vector<skell::research::Complex> work(n);
            for(std::size_t k=0;k<p;++k)for(unsigned route=0;route<4;++route){
                std::fill(work.begin(),work.end(),skell::research::Complex{});for(std::size_t j=0;j<b&&start+k*b+j<end;++j)work[j]=ir[start+k*b+j][route];
                fft.run(work.data(),false);for(std::size_t j=0;j<f;++j)h[j*p+k][(route%2)*2+route/2]={work[j].real(),work[j].imag()};
            }
        }
        std::size_t bytes() const noexcept {return rev.capacity()*sizeof(std::size_t)+roots.capacity()*sizeof(C)+h.capacity()*sizeof(Matrix);}
    };
private:
    const std::shared_ptr<const Plan> plan;
    const std::vector<std::size_t>& rev;
    const std::vector<C>& roots;
    const std::vector<Matrix>& h;
    std::vector<Pair> x;
    std::vector<unsigned char> valid;
    std::vector<Pair> sum,inverseInput;
    std::vector<S> capture,forwardInput,ready,nextReady,overlap;
    Job forward,inverse;
    std::size_t fill=0,block=0,writeSlot=0,macSlot=0,bin=0;
    bool started=false;
    bool captured=false,forwardActive=false,inverseActive=false;
    std::size_t macCount=0;
    using Bins=void(*)(const Matrix*,const Pair*,const unsigned char*,Pair*,std::size_t,std::size_t,std::size_t,std::size_t,std::size_t,bool) noexcept;
    template<bool Full> static Pair scalarDot(const Matrix* a,const Pair* z,const unsigned char* valid,std::size_t p,std::size_t slots,std::size_t s) noexcept {
        Pair v{};for(std::size_t k=0;k<p;++k){if(Full||valid[s]){const auto& m=a[k];const auto& t=z[s];v.l+=m[0]*t.l+m[2]*t.r;v.r+=m[1]*t.l+m[3]*t.r;}s=s?s-1:slots-1;}return v;
    }
    static void scalarBins(const Matrix* h,const Pair* x,const unsigned char* valid,Pair* sum,std::size_t p,std::size_t slots,std::size_t s,std::size_t first,std::size_t end,bool full) noexcept {
        if(full)for(auto i=first;i<end;++i)sum[i]=scalarDot<true>(h+i*p,x+i*slots,valid,p,slots,s);
        else for(auto i=first;i<end;++i)sum[i]=scalarDot<false>(h+i*p,x+i*slots,valid,p,slots,s);
    }
#if defined(SKELL_IR_VECTOR_AVX2)
    // Two complex output channels in one vector, exact double precision.
    template<bool Full> __attribute__((target("avx2"),always_inline)) static inline Pair vectorDot(const Matrix* a,const Pair* z,const unsigned char* valid,std::size_t p,std::size_t slots,std::size_t s) noexcept {
        static_assert(sizeof(C)==16&&sizeof(Pair)==32&&sizeof(Matrix)==64);
        auto sum=_mm256_setzero_pd();
        for(std::size_t k=0;k<p;++k){if(Full||valid[s]){
            __m256d left,right;std::memcpy(&left,&a[k][0],32);std::memcpy(&right,&a[k][2],32);
            const auto& t=z[s];
            const auto l=_mm256_addsub_pd(_mm256_mul_pd(left,_mm256_set1_pd(t.l.re)),_mm256_mul_pd(_mm256_permute_pd(left,5),_mm256_set1_pd(t.l.im)));
            const auto r=_mm256_addsub_pd(_mm256_mul_pd(right,_mm256_set1_pd(t.r.re)),_mm256_mul_pd(_mm256_permute_pd(right,5),_mm256_set1_pd(t.r.im)));
            sum=_mm256_add_pd(sum,_mm256_add_pd(l,r));
        }s=s?s-1:slots-1;}
        alignas(32) double out[4];_mm256_store_pd(out,sum);return {{out[0],out[1]},{out[2],out[3]}};
    }
    __attribute__((target("avx2"))) static void vectorBins(const Matrix* h,const Pair* x,const unsigned char* valid,Pair* sum,std::size_t p,std::size_t slots,std::size_t s,std::size_t first,std::size_t end,bool full) noexcept {
        if(full)for(auto i=first;i<end;++i)sum[i]=vectorDot<true>(h+i*p,x+i*slots,valid,p,slots,s);
        else for(auto i=first;i<end;++i)sum[i]=vectorDot<false>(h+i*p,x+i*slots,valid,p,slots,s);
    }
#endif
#if defined(SKELL_IR_VECTOR_SSE2)
    static __m128d mulSSE2(C h,C x) noexcept {
        const auto v=_mm_set_pd(h.im,h.re);
        const auto a=_mm_mul_pd(v,_mm_set1_pd(x.re));
        const auto b=_mm_mul_pd(_mm_shuffle_pd(v,v,1),_mm_set_pd(x.im,-x.im));
        return _mm_add_pd(a,b);
    }
    template<bool Full> static Pair sseDot(const Matrix* a,const Pair* z,const unsigned char* valid,std::size_t p,std::size_t slots,std::size_t s) noexcept {
        auto l=_mm_setzero_pd(),r=l;
        for(std::size_t k=0;k<p;++k){if(Full||valid[s]){
            const auto& m=a[k];const auto& t=z[s];
            l=_mm_add_pd(l,_mm_add_pd(mulSSE2(m[0],t.l),mulSSE2(m[2],t.r)));
            r=_mm_add_pd(r,_mm_add_pd(mulSSE2(m[1],t.l),mulSSE2(m[3],t.r)));
        }s=s?s-1:slots-1;}
        alignas(16) double a1[2],a2[2];_mm_store_pd(a1,l);_mm_store_pd(a2,r);return {{a1[0],a1[1]},{a2[0],a2[1]}};
    }
    static void sseBins(const Matrix* h,const Pair* x,const unsigned char* valid,Pair* sum,std::size_t p,std::size_t slots,std::size_t s,std::size_t first,std::size_t end,bool full) noexcept {
        if(full)for(auto i=first;i<end;++i)sum[i]=sseDot<true>(h+i*p,x+i*slots,valid,p,slots,s);
        else for(auto i=first;i<end;++i)sum[i]=sseDot<false>(h+i*p,x+i*slots,valid,p,slots,s);
    }
#endif
    Bins bins=scalarBins;

    static std::size_t log2(std::size_t v) noexcept {std::size_t k=0;while(v>1){v>>=1;++k;}return k;}
    template<bool Inv,class Load,class Store>
    void advance(Job& job,Load load,Store store,std::size_t count) noexcept {
        const bool last=fill>=b-group;
        std::size_t left=(budget-(Inv?0:2))*group+(!Inv&&last?1:0);
        if constexpr(Inv){while(left&&job.loaded<n){const auto i=job.loaded++;job.work[rev[i]]=load(i);--left;}}
        else {
            while(left&&job.loaded<b){const auto i=job.loaded++;const auto v=load(i);const auto k=rev[i];job.work[k]=v;job.work[k+1]=v;--left;}
            if(job.loaded==b&&job.len==2){job.len=4;job.stride=n/4;}
        }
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
        const auto end=std::min(f,bin+group+(fill>=b-group?1:0));
        bins(h.data(),x.data(),valid.data(),sum.data(),p,slots,macSlot,bin,end,macCount==p);bin=end;
    }
    void inverseTick() noexcept {
        advance<true>(inverse,[this](std::size_t i){const auto& q=inverseInput[i<=b?i:n-i];const auto l=i<=b?q.l:q.l.conj(),r=i<=b?q.r:q.r.conj();return l+C(-r.imag(),r.real());},[this](std::size_t i){
            const auto a=inverse.work[i]*invN,z=inverse.work[i+b]*invN;
            nextReady[i]={a.real()+overlap[i][0],a.imag()+overlap[i][1]};overlap[i]={z.real(),z.imag()};
        },b);
    }
public:
    VectorTier(std::shared_ptr<const Plan> shared,std::size_t offset=0)
        :b(shared->b),n(shared->n),f(shared->f),p(shared->p),slots(p+1),budget(log2(n)+3),group(std::min<std::size_t>(b,Group)),invN(1./double(n)),plan(std::move(shared)),rev(plan->rev),roots(plan->roots),h(plan->h),x(f*slots),valid(slots),sum(f),inverseInput(f),capture(b),forwardInput(b),ready(b),nextReady(b),overlap(b),forward(n),inverse(n),fill(offset%b){
#if defined(SKELL_IR_VECTOR_SSE2)
        if constexpr(AllowVector)bins=sseBins;
#endif
#if defined(SKELL_IR_VECTOR_AVX2)
        if constexpr(AllowVector&&!ForceSSE2)if(__builtin_cpu_supports("avx2"))bins=vectorBins;
#endif
    }
    S tick(S s) noexcept {
        const auto out=ready[fill];capture[fill]=s;captured=captured||s[0]!=0.||s[1]!=0.;
        const auto phase=fill&(group-1);
        if(forwardActive&&phase==0)forwardTick();
        if(macCount&&phase==group/3)macTick();
        if(inverseActive){if(phase==(2*group)/3)inverseTick();}
        else {nextReady[fill]=overlap[fill];overlap[fill]={};}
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
template<unsigned Group=64,bool AllowVector=true,bool ForceSSE2=false> class VectorStereoIR {
    static_assert(Group==4||Group==8||Group==16||Group==32||Group==64);
public:
    using Frame=skell::research::Stereo;
    using Tap=skell::research::Tap;
    static constexpr unsigned bufferingLatency=0;
    static std::size_t drainFrames(std::size_t taps) noexcept {
        std::size_t b=16;while(b<65536&&taps>32*b)b*=8;const auto partitions=(taps>4*b?(taps-4*b+b-1)/b:0);
        return partitions?(partitions+5)*b-taps:0;
    }
    using Tier=VectorTier<Group,AllowVector,ForceSSE2>;
    struct Plan {
        std::vector<std::pair<std::size_t,Tap>> head;
        std::vector<std::shared_ptr<const typename Tier::Plan>> tiers;
        std::size_t immutableBytes() const noexcept {std::size_t bytes=head.capacity()*sizeof(typename decltype(head)::value_type);for(const auto& t:tiers)bytes+=t->bytes();return bytes;}
    };
    static std::shared_ptr<const Plan> preparePlan(const std::vector<Tap>& ir){
        if(ir.empty()||ir.size()>1920000)throw std::invalid_argument("IR length");
        for(auto t:ir)for(auto v:t)if(!std::isfinite(v)||std::abs(v)>64.)throw std::invalid_argument("IR samples");
        auto plan=std::make_shared<Plan>();
        for(std::size_t i=0;i<std::min<std::size_t>(64,ir.size());++i)if(ir[i]!=Tap{})plan->head.emplace_back(i,ir[i]);
        for(std::size_t b=16,begin=64;begin<ir.size();b*=8,begin=4*b){
            const auto end=std::min(ir.size(),b>=65536?ir.size():32*b);
            bool any=false;for(std::size_t i=begin;i<end&&!any;++i)any=ir[i]!=Tap{};
            if(any)plan->tiers.emplace_back(std::make_shared<const typename Tier::Plan>(ir,begin,end,b));
        }
        return plan;
    }
    explicit VectorStereoIR(const std::vector<Tap>& ir):VectorStereoIR(preparePlan(ir)){}
    // Share only immutable data. The offset represents a silent pre-history,
    // not output delay. Each instance has independent histories and ownership.
    explicit VectorStereoIR(std::shared_ptr<const Plan> prepared,std::size_t offset=0):plan(std::move(prepared)){
        if(!plan)throw std::invalid_argument("missing IR plan");
        for(const auto& tier:plan->tiers)tiers.emplace_back(std::make_unique<Tier>(tier,offset));
    }
    Frame tick(Frame s) noexcept {
        for(auto& v:s)if(!std::isfinite(v)||std::abs(v)>64.)v=0.;
        hist[pos]=s;Frame out{};
        for(const auto& entry:plan->head){const auto& t=entry.second;const auto& a=hist[(pos+64-entry.first)%64];out[0]+=t[0]*a[0]+t[1]*a[1];out[1]+=t[2]*a[0]+t[3]*a[1];}
        pos=(pos+1)%64;
        for(auto& tier:tiers){const auto v=tier->tick(s);out[0]+=v[0];out[1]+=v[1];}return out;
    }
    void process(const Frame* in,Frame* out,std::size_t count) noexcept {for(std::size_t i=0;i<count;++i)out[i]=tick(in[i]);}
private:
    const std::shared_ptr<const Plan> plan;
    std::array<Frame,64> hist{};std::size_t pos=0;
    std::vector<std::unique_ptr<Tier>> tiers;
};
}

#if defined(SKELL_IR_VECTOR_AVX2)
#undef SKELL_IR_VECTOR_AVX2
#endif

#if defined(SKELL_IR_VECTOR_SSE2)
#undef SKELL_IR_VECTOR_SSE2
#endif
