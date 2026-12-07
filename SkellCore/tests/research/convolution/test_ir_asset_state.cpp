#include "IRAssetState.h"
#include "VectorStereoIR.h"
#include <cassert>
#include <limits>
#include <iostream>
using namespace skellcore::experimental::convolution;
static void rejects(const std::vector<unsigned char>& b){try{(void)decodeIRAsset(b.data(),b.size());assert(false);}catch(const std::invalid_argument&){}}
int main(){
    IRAssetState s;s.source={Impulse(4800),48000};s.source.taps[480]={.31,-.2,.11,.25};s.source.taps[960]={-.05,.1,.02,-.2};s.shape={10,5,.8,.4,6,2200,1.2};s.wet=.37;
    const auto bytes=encodeIRAsset(s);auto r=decodeIRAsset(bytes.data(),bytes.size());assert(r.source.taps==s.source.taps&&r.source.sampleRate==s.source.sampleRate&&r.wet==s.wet);assert(encodeIRAsset(r)==bytes);
    for(unsigned fs:{44100u,48000u,96000u,192000u}){auto a=prepareIRAsset(s,fs),b=prepareIRAsset(r,fs);assert(a==b);VectorStereoIR<> x(a),y(b);for(unsigned i=0;i<10000;++i){const IRFrame p{i==0?.5:0.,i==3?-.7:0.};assert(x.tick(p)==y.tick(p));}}
    auto b=bytes;b[4]=2;rejects(b);b=bytes;b[100]^=1;rejects(b);b=bytes;b.pop_back();rejects(b);b=bytes;b.push_back(0);rejects(b);b=bytes;b[12]=255;rejects(b);rejects({});
    // A maliciously recomputed checksum must not bypass semantic validation.
    b=bytes;for(unsigned i=0;i<8;++i)b[72+i]=0xff;const auto crc=asset_detail::crc(b.data(),b.size()-4);for(unsigned i=0;i<4;++i)b[b.size()-4+i]=static_cast<unsigned char>(crc>>(8*i));rejects(b);
    s.source.taps[0][0]=std::numeric_limits<double>::infinity();try{encodeIRAsset(s);assert(false);}catch(const std::invalid_argument&){}
    std::cout<<"embedded IR round-trip, four-rate rendering parity and malformed state rejection passed\n";
}
