#pragma once
#include "ResampleIR.h"
#include <cstdint>
#include <cstring>
#include <istream>
#include <limits>
namespace skellcore::experimental::convolution {
// Off-thread, bounded RIFF/WAVE import. No implicit resampling, trim or normalization.
// Mono -> LL/RR, stereo -> LL/RR, four channels require explicit LL/LR/RL/RR consent.
struct DecodedIR {Impulse taps;unsigned sampleRate=0;};
inline DecodedIR decodeWavIR(std::istream& file,bool fourRouteOrder=false){
    auto fail=[](){throw std::invalid_argument("invalid or unsupported IR WAV");};
    auto read=[&](unsigned char* p,std::size_t n){if(!file.read(reinterpret_cast<char*>(p),static_cast<std::streamsize>(n)))fail();};
    auto u16=[](const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8);};
    auto u32=[](const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);};
    unsigned char header[12]{};read(header,12);
    if(std::memcmp(header,"RIFF",4)||std::memcmp(header+8,"WAVE",4))fail();
    const auto size=u32(header+4);if(size<4||size>32u*1024u*1024u)fail();
    std::size_t remaining=size-4;bool fmt=false,data=false;unsigned format=0,ch=0,bits=0,align=0,sourceRate=0;Impulse result;
    while(remaining){
        if(remaining<8)fail();
        unsigned char chunk[8]{};read(chunk,8);remaining-=8;
        const std::size_t n=u32(chunk+4),padded=n+(n&1u);if(padded>remaining)fail();
        if(!std::memcmp(chunk,"fmt ",4)){
            if(fmt||data||n<16||n>64)fail();
            unsigned char f[64]{};read(f,n);format=u16(f);ch=u16(f+2);bits=u16(f+14);align=u16(f+12);
            sourceRate=u32(f+4);
            // DAW-exported extensible PCM/float: require the canonical subtype GUID
            // and full-width valid bits. Channel mapping remains explicitly requested.
            if(format==0xfffe){
                static constexpr unsigned char guidTail[12]{0,0,16,0,128,0,0,170,0,56,155,113};
                if(n<40||u16(f+16)<22||std::size_t(u16(f+16))+18>n||u16(f+18)!=bits||std::memcmp(f+28,guidTail,12))fail();
                const auto sub=u32(f+24);if(sub!=1&&sub!=3)fail();format=sub;
            }
            if((format!=1&&format!=3)||(ch!=1&&ch!=2&&ch!=4)||(ch==4&&!fourRouteOrder)||(sourceRate<8000||sourceRate>192000)||(format==3?bits!=32:(bits!=16&&bits!=24&&bits!=32))||align!=ch*bits/8||u32(f+8)!=sourceRate*align)fail();
            fmt=true;
        } else if(!std::memcmp(chunk,"data",4)){
            if(!fmt||data||!n||n%align||n/align>PreparedIRBank::maxTotalTaps)fail();
            result.resize(n/align);
            for(auto& tap:result){unsigned char frame[16]{};read(frame,align);double v[4]{};
                for(unsigned c=0;c<ch;++c){const auto* p=frame+c*(bits/8);const auto raw=bits==16?u16(p):bits==24?(std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)):u32(p);
                    if(format==3){static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);float x;const std::uint32_t word=raw;std::memcpy(&x,&word,4);v[c]=x;}
                    else {const auto full=std::int64_t{1}<<bits,sign=full/2;const auto s=std::int64_t(raw);v[c]=double(s>=sign?s-full:s)/double(sign);}
                    if(!std::isfinite(v[c])||std::abs(v[c])>64.)fail();
                }
                tap=ch==4?IRTap{v[0],v[1],v[2],v[3]}:IRTap{v[0],0.,0.,ch==1?v[0]:v[1]};
            }data=true;
        }else {unsigned char skip[4096];for(std::size_t left=n;left;){const auto k=std::min(left,sizeof(skip));read(skip,k);left-=k;}}
        if(n&1u){unsigned char pad;read(&pad,1);}remaining-=padded;
    }
    if(!fmt||!data||file.peek()!=std::char_traits<char>::eof())fail();
    return {std::move(result),sourceRate};
}
// Existing strict API retained; mismatch must never implicitly resample.
inline Impulse importWavIR(std::istream& file,unsigned expectedRate,bool fourRouteOrder=false){
    if(expectedRate<8000||expectedRate>192000)throw std::invalid_argument("IR rate");
    auto decoded=decodeWavIR(file,fourRouteOrder);
    if(decoded.sampleRate!=expectedRate)throw std::invalid_argument("IR rate mismatch");
    return std::move(decoded.taps);
}
inline ResampledIR importResampledWavIR(std::istream& file,unsigned targetRate,bool fourRouteOrder=false){
    auto decoded=decodeWavIR(file,fourRouteOrder);
    return resampleIR(decoded.taps,decoded.sampleRate,targetRate);
}
}
