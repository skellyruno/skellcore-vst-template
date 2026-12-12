#include <SkellCore/ActivationProof.h>
#include <openssl/evp.h>
#include <openssl/core_names.h>
#include <openssl/ec.h>
#include <openssl/bn.h>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
using namespace skell::license;
void require(bool ok) { if (!ok) { std::cerr << "activation proof failed\n"; std::exit(1); } }
using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using Md = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
struct Signer : DeviceSigner {
    Key key;
    bool ec, fail = false, replay = false;
    DeviceSignature last{};
    explicit Signer(bool p256) : key(p256 ? EVP_PKEY_Q_keygen(nullptr,nullptr,"EC","prime256v1") : EVP_PKEY_Q_keygen(nullptr,nullptr,"ED25519"),EVP_PKEY_free), ec(p256) { require(bool(key)); }
    bool publicKey(DeviceKey& out) noexcept override {
        out.size = ec ? 65 : 32;
        return ec ? EVP_PKEY_get_octet_string_param(key.get(),OSSL_PKEY_PARAM_PUB_KEY,out.bytes.data(),out.bytes.size(),&out.size)==1 : EVP_PKEY_get_raw_public_key(key.get(),out.bytes.data(),&out.size)==1;
    }
    bool sign(const std::uint8_t* msg,std::size_t len,DeviceSignature& out) noexcept override {
        if(fail) return false;
        if(replay) {out=last;return true;}
        Md md(EVP_MD_CTX_new(),EVP_MD_CTX_free);
        std::array<unsigned char,80> buf{}; std::size_t n=buf.size();
        if(!md || EVP_DigestSignInit(md.get(),nullptr,ec?EVP_sha256():nullptr,nullptr,key.get())!=1 || EVP_DigestSign(md.get(),buf.data(),&n,msg,len)!=1) return false;
        if(ec) {
            const auto* ptr=buf.data();
            std::unique_ptr<ECDSA_SIG,decltype(&ECDSA_SIG_free)> sig(d2i_ECDSA_SIG(nullptr,&ptr,n),ECDSA_SIG_free);
            const BIGNUM *r=nullptr,*s=nullptr;
            if(!sig) return false;
            ECDSA_SIG_get0(sig.get(),&r,&s);
            if(BN_bn2binpad(r,out.data(),32)!=32 || BN_bn2binpad(s,out.data()+32,32)!=32) return false;
        } else {if(n!=64)return false;std::copy_n(buf.begin(),64,out.begin());}
        last=out;return true;
    }
};
int main(int argc,char** argv) {
    Id owner{}, product{}; ActivationNonce nonce{};
    owner.fill('o'); product.fill('p'); nonce.fill('n');
    std::ofstream f;
    if(argc==2) {f.open(argv[1],std::ios::binary);require(bool(f));}
    for(bool ec : {false,true}) {
        Signer signer(ec); ActivationProof proof{};
        require(makeActivationProof(owner,product,nonce,signer,proof));
        require(proof.key.size==(ec?65u:32u));
        const char ed[]="SKELL-ACTIVATE-V1", p256[]="SKELL-ACTIVATE-P256-V1";
        std::vector<std::uint8_t> msg;
        if(ec) msg.insert(msg.end(),p256,p256+sizeof(p256)); else msg.insert(msg.end(),ed,ed+sizeof(ed));
        msg.insert(msg.end(),owner.begin(),owner.end());msg.insert(msg.end(),product.begin(),product.end());
        msg.insert(msg.end(),proof.key.bytes.begin(),proof.key.bytes.begin()+proof.key.size);
        msg.insert(msg.end(),nonce.begin(),nonce.end());
        require(verifyDeviceProof(proof.key,msg.data(),msg.size(),proof.signature));
        for(std::size_t i=0;i<msg.size();++i) {msg[i]^=1;require(!verifyDeviceProof(proof.key,msg.data(),msg.size(),proof.signature));msg[i]^=1;}
        if(f.is_open()) {f.put(static_cast<char>(proof.key.size)); f.write(reinterpret_cast<const char*>(proof.key.bytes.data()),proof.key.size); f.write(reinterpret_cast<const char*>(proof.signature.data()),proof.signature.size()); require(bool(f));}
        auto changed=nonce; changed[0]^=1; signer.replay=true;
        require(!makeActivationProof(owner,product,changed,signer,proof));require(proof.key.size==0);
        signer.replay=false;signer.fail=true;
        require(!makeActivationProof(owner,product,nonce,signer,proof));require(proof.key.size==0);
        signer.fail=false;
        require(!makeActivationProof(Id{},product,nonce,signer,proof));
        require(!makeActivationProof(owner,Id{},nonce,signer,proof));
        require(!makeActivationProof(owner,product,ActivationNonce{},signer,proof));
        std::cout<<(ec?"P-256":"Ed25519")<<": proof and "<<msg.size()<<" mutations passed\n";
    }
}
