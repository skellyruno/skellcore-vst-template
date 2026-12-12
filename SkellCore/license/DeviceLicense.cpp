#include <SkellCore/DeviceLicense.h>
#include <openssl/evp.h>
#include <openssl/core_names.h>
#include <openssl/params.h>
#include <openssl/rand.h>
#include <openssl/ec.h>
#include <openssl/bn.h>
#include <algorithm>
#include <memory>

namespace skell::license {
namespace {
using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using Ctx = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
using Md = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
Key parse(const DeviceKey& d) noexcept {
    Key key(nullptr, EVP_PKEY_free);
    if (d.size == 32 && std::any_of(d.bytes.begin(), d.bytes.begin()+32, [](auto b){ return b != 0; })) {
        key.reset(EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, d.bytes.data(), 32));
    } else if (d.size == 65 && d.bytes[0] == 4) {
        Ctx ctx(EVP_PKEY_CTX_new_from_name(nullptr, "EC", nullptr), EVP_PKEY_CTX_free);
        char group[] = "prime256v1";
        auto point = d.bytes;
        OSSL_PARAM params[] = {
            OSSL_PARAM_construct_utf8_string(OSSL_PKEY_PARAM_GROUP_NAME, group, 0),
            OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, point.data(), point.size()),
            OSSL_PARAM_construct_end()};
        EVP_PKEY* raw = nullptr;
        if (!ctx || EVP_PKEY_fromdata_init(ctx.get()) != 1) return key;
        const int result = EVP_PKEY_fromdata(ctx.get(), &raw, EVP_PKEY_PUBLIC_KEY, params);
        key.reset(raw);
        if (result != 1 || !key) return Key(nullptr, EVP_PKEY_free);
        Ctx check(EVP_PKEY_CTX_new(key.get(), nullptr), EVP_PKEY_CTX_free);
        if (!check || EVP_PKEY_public_check(check.get()) != 1) return Key(nullptr, EVP_PKEY_free);
    }
    return key;
}
constexpr char edDomain[] = "SKELL-DEVICE-ED25519-V1";
constexpr char ecDomain[] = "SKELL-DEVICE-P256-V1";
constexpr char localDomain[] = "SKELL-LOCAL-PROOF-V1";
}
bool deriveDeviceId(const DeviceKey& d, DeviceId& out) noexcept {
    out.fill(0);
    if (!parse(d)) return false;
    const auto* domain = d.size == 32 ? edDomain : ecDomain;
    const auto n = d.size == 32 ? sizeof(edDomain) : sizeof(ecDomain);
    Md md(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    unsigned len = 0;
    DeviceId digest{};
    if (!md || EVP_DigestInit_ex(md.get(), EVP_sha256(), nullptr) != 1 ||
        EVP_DigestUpdate(md.get(), domain, n) != 1 || EVP_DigestUpdate(md.get(), d.bytes.data(), d.size) != 1 ||
        EVP_DigestFinal_ex(md.get(), digest.data(), &len) != 1 || len != digest.size()) return false;
    out = digest;
    return true;
}
bool verifyDeviceProof(const DeviceKey& d, const std::uint8_t* msg, std::size_t len,
                       const DeviceSignature& sig) noexcept {
    if (!msg || len == 0 || len > 4096) return false;
    auto key = parse(d);
    Md md(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!key || !md) return false;
    if (d.size == 32) {
        return EVP_DigestVerifyInit(md.get(), nullptr, nullptr, nullptr, key.get()) == 1 &&
            EVP_DigestVerify(md.get(), sig.data(), sig.size(), msg, len) == 1;
    }
    using Sig = std::unique_ptr<ECDSA_SIG, decltype(&ECDSA_SIG_free)>;
    using Bn = std::unique_ptr<BIGNUM, decltype(&BN_free)>;
    Sig der(ECDSA_SIG_new(), ECDSA_SIG_free);
    Bn r(BN_bin2bn(sig.data(), 32, nullptr), BN_free), s(BN_bin2bn(sig.data()+32, 32, nullptr), BN_free);
    if (!der || !r || !s || ECDSA_SIG_set0(der.get(), r.get(), s.get()) != 1) return false;
    r.release(); s.release();
    std::array<unsigned char, 80> encoded{};
    const int count = i2d_ECDSA_SIG(der.get(), nullptr);
    if (count <= 0 || static_cast<std::size_t>(count) > encoded.size()) return false;
    auto* ptr = encoded.data();
    if (i2d_ECDSA_SIG(der.get(), &ptr) != count) return false;
    return EVP_DigestVerifyInit(md.get(), nullptr, EVP_sha256(), nullptr, key.get()) == 1 &&
        EVP_DigestVerify(md.get(), encoded.data(), static_cast<std::size_t>(count), msg, len) == 1;
}
BoundStatus verifyBound(const std::uint8_t* bytes, std::size_t size, const TrustedKey* keys,
                        std::size_t count, const Id& product, DeviceSigner& signer) noexcept {
    DeviceKey pub{}; DeviceId id{};
    if (!signer.publicKey(pub) || !deriveDeviceId(pub, id)) return BoundStatus::deviceUnavailable;
    if (verify(bytes, size, keys, count, product, id) != Status::valid) return BoundStatus::invalidLicense;
    std::array<std::uint8_t, sizeof(localDomain)+32+licenseSize> msg{};
    std::copy_n(localDomain, sizeof(localDomain), msg.begin());
    if (RAND_bytes(msg.data()+sizeof(localDomain), 32) != 1) return BoundStatus::deviceUnavailable;
    std::copy_n(bytes, licenseSize, msg.begin()+sizeof(localDomain)+32);
    DeviceSignature sig{};
    if (!signer.sign(msg.data(), msg.size(), sig)) return BoundStatus::deviceUnavailable;
    return verifyDeviceProof(pub, msg.data(), msg.size(), sig) ? BoundStatus::valid : BoundStatus::invalidProof;
}
}
