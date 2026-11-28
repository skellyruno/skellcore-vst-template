#include "WavIRImport.h"
#include "PipelinedIRBank.h"
#include <sstream>
#include <cassert>
#include <string>
using namespace skellcore::experimental::convolution;
static std::string word(unsigned n,unsigned bytes){std::string s;for(unsigned i=0;i<bytes;++i)s+=char((n>>(8*i))&255);return s;}
static std::string wav(unsigned format,unsigned ch,unsigned bits,const std::string& audio){unsigned a=ch*bits/8;auto body=std::string("WAVEfmt ")+word(16,4)+word(format,2)+word(ch,2)+word(48000,4)+word(48000*a,4)+word(a,2)+word(bits,2)+"JUNK"+word(1,4)+"x"+std::string(1,'\0')+"data"+word(unsigned(audio.size()),4)+audio;if(audio.size()&1)body+='\0';return "RIFF"+word(unsigned(body.size()),4)+body;}
static Impulse read(const std::string& s,unsigned rate=48000,bool four=false){std::istringstream f(s,std::ios::binary);return importWavIR(f,rate,four);}
static void rejects(const std::string& s,unsigned rate=48000,bool four=false){try{read(s,rate,four);assert(false);}catch(const std::invalid_argument&){}}
int main(){
    auto m=wav(1,1,16,word(0x4000,2)+word(0x8000,2));auto a=read(m);assert((a==Impulse{{.5,0,0,.5},{-1,0,0,-1}}));
    auto b=read(wav(1,2,24,word(0x400000,3)+word(0xc00000,3)));assert((b==Impulse{{.5,0,0,-.5}}));
    auto f=wav(3,4,32,word(0x3f000000,4)+word(0xbe800000,4)+word(0x3e800000,4)+word(0x3f800000,4));rejects(f);auto c=read(f,48000,true);assert((c==Impulse{{.5,-.25,.25,1}}));
    assert((read(wav(1,1,32,word(0x80000000,4)))==Impulse{{-1,0,0,-1}}));
    rejects(m,44100);rejects(m.substr(0,m.size()-1));rejects(m+"x");rejects(wav(3,1,32,word(0x7fc00000,4)));rejects(wav(1,3,16,std::string(6,'\0')));rejects(wav(1,1,16,"x"));
    PipelinedIRBank bank;bank.prepare({c},48000);assert((bank.tick({1.,0.})==IRFrame{.5,.25}));assert((bank.tick({0.,1.})==IRFrame{-.25,1.}));assert((bank.tick({0.,0.})==IRFrame{}));
}
