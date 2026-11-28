#include "WavIRImport.h"
#include <cassert>
#include <sstream>
#include <string>
#include <complex>
#include <iostream>
using namespace skellcore::experimental::convolution;
static std::string word(unsigned n,unsigned bytes){std::string s;for(unsigned i=0;i<bytes;++i)s+=char((n>>(8*i))&255);return s;}
static std::string make(unsigned sub,unsigned ch,unsigned bits,bool ext){
    const unsigned rate=48000,align=ch*bits/8;
    std::string fmt=word(ext?0xfffe:sub,2)+word(ch,2)+word(rate,4)+word(rate*align,4)+word(align,2)+word(bits,2);
    if(ext){fmt+=word(22,2)+word(bits,2)+word(0,4)+word(sub,4);const char tail[12]{0,0,16,0,char(128),0,0,char(170),0,56,char(155),113};fmt.append(tail,12);}
    std::string audio(1200*align,0);for(unsigned c=0;c<ch;++c){const auto sample=sub==3?word(0x3e800000,4):word(1u<<(bits-3),bits/8);audio.replace(480*align+c*bits/8,bits/8,sample);}
    auto body=std::string("WAVEfmt ")+word(unsigned(fmt.size()),4)+fmt+"data"+word(unsigned(audio.size()),4)+audio;
    return "RIFF"+word(unsigned(body.size()),4)+body;
}
int main(){
    for(unsigned sub:{1u,3u})for(unsigned ch:{1u,2u,4u}){
        auto raw=make(sub,ch,sub==1?24:32,true);std::istringstream a(raw,std::ios::binary),b(raw,std::ios::binary);auto d=decodeWavIR(a,ch==4);assert(d.sampleRate==48000&&d.taps.size()==1200);
        assert((d.taps[480]==IRTap{.25,ch==4?.25:0.,ch==4?.25:0.,.25}));
        auto res=importResampledWavIR(b,96000,ch==4);IRTap sum{};for(auto t:res.taps)for(unsigned c=0;c<4;++c)sum[c]+=t[c];for(unsigned c=0;c<4;++c)assert(std::abs(sum[c]-d.taps[480][c])<1.e-5);
        std::istringstream mismatch(raw,std::ios::binary);try{importWavIR(mismatch,96000,ch==4);assert(false);}catch(const std::invalid_argument&){}
    }
    auto bad=make(1,4,24,true);bad[48]=char(99);std::istringstream malformed(bad,std::ios::binary);try{decodeWavIR(malformed,true);assert(false);}catch(const std::invalid_argument&){}
    std::istringstream unconfirmed(make(3,4,32,true),std::ios::binary);try{decodeWavIR(unconfirmed);assert(false);}catch(const std::invalid_argument&){}
    std::cout<<"Six extensible WAV configurations and explicit resampling passed\n";
}
