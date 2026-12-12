#include <SkellCore/License.h>
#include <openssl/evp.h>
#include <algorithm>
#include <memory>

namespace skell::license {
namespace {
constexpr std::array<std::uint8_t, 8> magic{{'S','K','E','L','L','I','C','1'}};
template<class T> bool nonzero(const T& a) noexcept {
    return std::any_of(a.begin(), a.end(), [](auto b) { return b != 0; });
}
}
Status verify(const std::uint8_t* b, std::size_t size,
              const TrustedKey* keys, std::size_t count,
              const Id& product, const DeviceId& device) noexcept {
    if (!b || size != licenseSize || !std::equal(magic.begin(), magic.end(), b))
        return Status::malformed;
    if (!nonzero(product) || !nonzero(device))
        return Status::invalidIdentity;
    const auto kid = (std::uint32_t(b[8]) << 24) | (std::uint32_t(b[9]) << 16)
                   | (std::uint32_t(b[10]) << 8) | std::uint32_t(b[11]);
    if (!keys || count == 0 || count > 32 || kid == 0)
        return Status::unknownKey;
    const TrustedKey* chosen = nullptr;
    for (std::size_t i = 0; i < count; ++i) {
        if (keys[i].id != kid) continue;
        if (chosen) return Status::unknownKey;
        chosen = &keys[i];
    }
    if (!chosen || !nonzero(chosen->key)) return Status::unknownKey;
    using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
    using Context = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
    Key key(EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr,
            chosen->key.data(), chosen->key.size()), EVP_PKEY_free);
    Context ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!key || !ctx || EVP_DigestVerifyInit(ctx.get(), nullptr, nullptr, nullptr, key.get()) != 1 ||
        EVP_DigestVerify(ctx.get(), b + payloadSize, 64, b, payloadSize) != 1)
        return Status::badSignature;
    if (!std::equal(product.begin(), product.end(), b + 12))
        return Status::wrongProduct;
    if (std::all_of(b + 28, b + 44, [](auto x) { return x == 0; }))
        return Status::invalidIdentity;
    if (!std::equal(device.begin(), device.end(), b + 44))
        return Status::wrongDevice;
    return Status::valid;
}
}
