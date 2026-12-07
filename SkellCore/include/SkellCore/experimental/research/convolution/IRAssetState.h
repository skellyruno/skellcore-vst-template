#pragma once
#include "WavIRImport.h"
#include <cstring>
#include <cstdint>
#include <limits>
namespace skellcore::experimental::convolution {
// Off-thread, self-contained original IR plus shaping and mix. No path lookup,
// no silent fallback. The host must stage the decoded engine before publication.
struct IRAssetState {
    DecodedIR source;
    IRShape shape;
    double wet=1.;
};
namespace asset_detail {
inline void validate(const IRAssetState& s){
    if(s.source.sampleRate<8000||s.source.sampleRate>192000||s.source.taps.empty()||s.source.taps.size()>PreparedIRBank::maxTotalTaps||!std::isfinite(s.wet)||s.wet<0.||s.wet>1.)throw std::invalid_argument("IR asset state");
    (void)shapeIR(Impulse(1),s.source.sampleRate,s.shape);
    for(const auto& tap:s.source.taps)for(double v:tap)if(!std::isfinite(v)||std::abs(v)>64.)throw std::invalid_argument("IR asset sample");
}
inline std::uint32_t crc(const unsigned char* p,std::size_t n)noexcept{
    std::uint32_t v=0xffffffffu;for(std::size_t i=0;i<n;++i){v^=p[i];for(unsigned j=0;j<8;++j)v=(v>>1)^((0u-(v&1u))&0xedb88320u);}return ~v;
}
inline void append(unsigned char*& b,std::uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)*b++=static_cast<unsigned char>(v>>(8*i));}
inline void real(unsigned char*& b,double v){static_assert(sizeof(double)==8&&std::numeric_limits<double>::is_iec559);std::uint64_t u;std::memcpy(&u,&v,8);append(b,u,8);}
inline std::uint64_t read(const unsigned char* p,unsigned n)noexcept{std::uint64_t v=0;for(unsigned i=0;i<n;++i)v|=std::uint64_t(p[i])<<(8*i);return v;}
inline double real(const unsigned char* p)noexcept{const auto u=read(p,8);double v;std::memcpy(&v,&u,8);return v;}
}
inline std::vector<unsigned char> encodeIRAsset(const IRAssetState& s){
    asset_detail::validate(s);const auto n=s.source.taps.size();std::vector<unsigned char> b(84+n*32);auto* out=b.data();
    for(unsigned char c:std::array<unsigned char,4>{'S','I','R','1'})*out++=c;
    asset_detail::append(out,1,4);asset_detail::append(out,s.source.sampleRate,4);asset_detail::append(out,n,4);
    for(double v:{s.shape.earlyMs,s.shape.transitionMs,s.shape.earlyGain,s.shape.lateGain,s.shape.extraDecayDbPerSecond,s.shape.lateLowpassHz,s.shape.width,s.wet})asset_detail::real(out,v);
    for(const auto& t:s.source.taps)for(double v:t)asset_detail::real(out,v);
    asset_detail::append(out,asset_detail::crc(b.data(),b.size()-4),4);return b;
}
inline IRAssetState decodeIRAsset(const unsigned char* b,std::size_t bytes){
    constexpr std::size_t header=80,footer=4;
    if(!b||bytes<header+footer||bytes>header+footer+32*PreparedIRBank::maxTotalTaps||std::memcmp(b,"SIR1",4)||asset_detail::read(b+4,4)!=1)throw std::invalid_argument("IR asset header");
    const auto n=asset_detail::read(b+12,4);if(!n||n>PreparedIRBank::maxTotalTaps||bytes!=header+footer+32*n||asset_detail::read(b+bytes-4,4)!=asset_detail::crc(b,bytes-4))throw std::invalid_argument("IR asset size or checksum");
    IRAssetState s;s.source.sampleRate=static_cast<unsigned>(asset_detail::read(b+8,4));
    double v[8];for(unsigned i=0;i<8;++i)v[i]=asset_detail::real(b+16+i*8);s.shape={v[0],v[1],v[2],v[3],v[4],v[5],v[6]};s.wet=v[7];
    s.source.taps.resize(static_cast<std::size_t>(n));std::size_t pos=header;
    for(auto& tap:s.source.taps)for(auto& a:tap){a=asset_detail::real(b+pos);pos+=8;}
    asset_detail::validate(s);return s;
}
inline Impulse prepareIRAsset(const IRAssetState& s,unsigned targetRate){
    asset_detail::validate(s);
    auto shaped=shapeIR(s.source.taps,s.source.sampleRate,s.shape);
    return resampleIR(shaped,s.source.sampleRate,targetRate).taps;
}
}
