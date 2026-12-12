#pragma once
#include <SkellCore/DeviceLicense.h>
#include <algorithm>

namespace skell::license {
using ActivationNonce = std::array<std::uint8_t, 32>;
struct ActivationProof {
    DeviceKey key{};
    DeviceSignature signature{};
};
// Worker/control thread only; owner/product/nonce must come from the trusted
// account flow. Never treat the supplied key or proof as evidence of a TPM.
inline bool makeActivationProof(const Id& owner, const Id& product,
                                const ActivationNonce& nonce, DeviceSigner& signer,
                                ActivationProof& out) noexcept {
    out = {};
    const auto nonzero = [](const auto& x) {
        return std::any_of(x.begin(), x.end(), [](auto b) { return b != 0; });
    };
    if (!nonzero(owner) || !nonzero(product) || !nonzero(nonce)) return false;
    ActivationProof candidate{};
    DeviceId id{};
    if (!signer.publicKey(candidate.key) || !deriveDeviceId(candidate.key, id)) return false;
    constexpr char ed[] = "SKELL-ACTIVATE-V1";
    constexpr char ec[] = "SKELL-ACTIVATE-P256-V1";
    std::array<std::uint8_t, sizeof(ec) + 16 + 16 + 65 + 32> message{};
    std::size_t used = 0;
    auto append = [&](const auto* data, std::size_t n) {
        std::copy_n(data, n, message.begin() + used); used += n;
    };
    if (candidate.key.size == 32) append(ed, sizeof(ed));
    else if (candidate.key.size == 65) append(ec, sizeof(ec));
    else return false;
    append(owner.data(), owner.size()); append(product.data(), product.size());
    append(candidate.key.bytes.data(), candidate.key.size); append(nonce.data(), nonce.size());
    if (!signer.sign(message.data(), used, candidate.signature) ||
        !verifyDeviceProof(candidate.key, message.data(), used, candidate.signature)) return false;
    out = candidate;
    return true;
}
}
