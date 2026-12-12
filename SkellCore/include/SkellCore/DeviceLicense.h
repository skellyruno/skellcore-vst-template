#pragma once
#include <SkellCore/License.h>

namespace skell::license {
// SEC1 uncompressed P-256 or raw Ed25519 public key. Signature is 64 bytes
// (P-256 IEEE P1363 r||s, or Ed25519). All operations are control-thread only.
struct DeviceKey {
    std::array<std::uint8_t, 65> bytes{};
    std::size_t size{};
};
using DeviceSignature = std::array<std::uint8_t, 64>;
class DeviceSigner {
public:
    virtual ~DeviceSigner() = default;
    virtual bool publicKey(DeviceKey&) noexcept = 0;
    virtual bool sign(const std::uint8_t*, std::size_t, DeviceSignature&) noexcept = 0;
};
enum class BoundStatus { valid, invalidLicense, deviceUnavailable, invalidProof };
bool deriveDeviceId(const DeviceKey&, DeviceId&) noexcept;
bool verifyDeviceProof(const DeviceKey&, const std::uint8_t*, std::size_t,
                       const DeviceSignature&) noexcept;
// Verifies a signed entitlement AND a fresh random local possession proof.
// Signer must be an independently trusted OS provider, not a project callback.
BoundStatus verifyBound(const std::uint8_t*, std::size_t, const TrustedKey*,
                        std::size_t, const Id&, DeviceSigner&) noexcept;
}
