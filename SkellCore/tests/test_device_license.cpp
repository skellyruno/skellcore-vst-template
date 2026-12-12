#include <SkellCore/DeviceLicense.h>
#include <openssl/evp.h>
#include <openssl/core_names.h>
#include <openssl/ec.h>
#include <openssl/bn.h>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <memory>
using namespace skell::license;
void require(bool ok) { if (!ok) { std::cerr << "device test failed\n"; std::exit(1); } }
using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using Md = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
struct TestSigner : DeviceSigner {
    Key key;
    bool ec, replay=false, unavailable=false;
    DeviceSignature last{};
    explicit TestSigner(bool p256) : key(p256 ? EVP_PKEY_Q_keygen(nullptr,nullptr,"EC","prime256v1") : EVP_PKEY_Q_keygen(nullptr,nullptr,"ED25519"), EVP_PKEY_free), ec(p256) { require(bool(key)); }
    bool publicKey(DeviceKey& out) noexcept override {
        out.size = ec ? 65 : 32;
        return ec ? EVP_PKEY_get_octet_string_param(key.get(), OSSL_PKEY_PARAM_PUB_KEY, out.bytes.data(), out.bytes.size(), &out.size)==1 : EVP_PKEY_get_raw_public_key(key.get(),out.bytes.data(),&out.size)==1;
    }
    bool sign(const std::uint8_t* msg, std::size_t len, DeviceSignature& out) noexcept override {
        if (unavailable) return false;
        if (replay) { out=last; return true; }
        Md md(EVP_MD_CTX_new(), EVP_MD_CTX_free);
        if (!md || EVP_DigestSignInit(md.get(),nullptr,ec?EVP_sha256():nullptr,nullptr,key.get())!=1) return false;
        std::array<unsigned char,80> buf{}; std::size_t n=buf.size();
        if (EVP_DigestSign(md.get(),buf.data(),&n,msg,len)!=1) return false;
        if (ec) {
            const auto* ptr=buf.data();
            std::unique_ptr<ECDSA_SIG,decltype(&ECDSA_SIG_free)> sig(d2i_ECDSA_SIG(nullptr,&ptr,n),ECDSA_SIG_free);
            const BIGNUM *r=nullptr,*s=nullptr;
            if (!sig) return false;
            ECDSA_SIG_get0(sig.get(),&r,&s);
            if (BN_bn2binpad(r,out.data(),32)!=32 || BN_bn2binpad(s,out.data()+32,32)!=32) return false;
        } else { if(n!=64) return false; std::copy_n(buf.begin(),64,out.begin()); }
        last=out; return true;
    }
};
int main(int argc, char** argv) {
    if (argc == 2) {
        std::ifstream f(argv[1], std::ios::binary);
        auto read=[&](auto& arr){return bool(f.read(reinterpret_cast<char*>(arr.data()),arr.size()));};
        TrustedKey trust{7,{}}; Id product{}; DeviceKey device{};
        std::array<std::uint8_t,licenseSize> token{};
        DeviceSignature signature{}; std::array<std::uint8_t,32> nonce{};
        Id owner{}; unsigned char length=0;
        require(read(trust.key) && read(product) && read(token) && bool(f.read(reinterpret_cast<char*>(&length),1)));
        device.size=length; require(device.size==32 || device.size==65);
        require(bool(f.read(reinterpret_cast<char*>(device.bytes.data()),length)) && read(owner) && read(nonce) && read(signature));
        require(f.peek()==std::char_traits<char>::eof());
        DeviceId id{}; require(deriveDeviceId(device,id));
        require(verify(token.data(),token.size(),&trust,1,product,id)==Status::valid);
        const char ed[]="SKELL-ACTIVATE-V1", ec[]="SKELL-ACTIVATE-P256-V1";
        std::array<std::uint8_t,160> msg{}; std::size_t pos=0;
        auto append=[&](const auto* data,std::size_t n){std::copy_n(data,n,msg.begin()+pos);pos+=n;};
        if(length==32) append(ed,sizeof(ed)); else append(ec,sizeof(ec));
        append(owner.data(),owner.size()); append(product.data(),product.size()); append(device.bytes.data(),length); append(nonce.data(),nonce.size());
        require(verifyDeviceProof(device,msg.data(),pos,signature));
        msg[pos-1]^=1; require(!verifyDeviceProof(device,msg.data(),pos,signature));
        std::cout<<"Python issuer / native verifier interoperability passed: "<<int(length)<<" byte key\n";
        return 0;
    }
    require(argc==1);
    TestSigner issuer(false);
    DeviceKey issuerPub{}; require(issuer.publicKey(issuerPub));
    TrustedKey trust{7,{}}; std::copy_n(issuerPub.bytes.begin(),32,trust.key.begin());
    Id product{}; product[0]=1;
    for (bool ec : {false,true}) {
        TestSigner dev(ec), wrong(ec);
        DeviceKey pub{}; DeviceId id{};
        require(dev.publicKey(pub)); require(deriveDeviceId(pub,id));
        std::array<std::uint8_t,licenseSize> blob{};
        std::copy_n("SKELLIC1",8,blob.begin()); blob[11]=7; blob[28]=1;
        std::copy(product.begin(),product.end(),blob.begin()+12);
        std::copy(id.begin(),id.end(),blob.begin()+44);
        DeviceSignature sig{}; require(issuer.sign(blob.data(),payloadSize,sig));
        std::copy(sig.begin(),sig.end(),blob.begin()+payloadSize);
        auto check=[&](DeviceSigner& s){return verifyBound(blob.data(),blob.size(),&trust,1,product,s);};
        require(check(dev)==BoundStatus::valid);
        dev.replay=true; require(check(dev)==BoundStatus::invalidProof); dev.replay=false;
        require(check(wrong)==BoundStatus::invalidLicense);
        dev.unavailable=true; require(check(dev)==BoundStatus::deviceUnavailable); dev.unavailable=false;
        for (std::size_t i=0;i<blob.size();++i) {blob[i]^=1;require(check(dev)!=BoundStatus::valid);blob[i]^=1;}
        require(check(dev)==BoundStatus::valid);
        auto bad=pub; bad.size=66; require(!deriveDeviceId(bad,id));
        if(ec){bad=pub;bad.bytes.fill(0);bad.bytes[0]=4;require(!deriveDeviceId(bad,id));}
        std::cout<<(ec?"P-256":"Ed25519")<<": local proof, replay, wrong device, unavailable signer, 140 mutations passed\n";
    }
}
