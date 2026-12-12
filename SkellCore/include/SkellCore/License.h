#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace skell::license {
using Id = std::array<std::uint8_t, 16>;
using DeviceId = std::array<std::uint8_t, 32>;
using PublicKey = std::array<std::uint8_t, 32>;
struct TrustedKey { std::uint32_t id; PublicKey key; };
enum class Status { valid, malformed, unknownKey, badSignature, wrongProduct, wrongDevice, invalidIdentity };
inline constexpr std::size_t payloadSize = 76;
inline constexpr std::size_t licenseSize = payloadSize + 64;

// Control/worker thread only. Trust keys must be compiled-in vendor keys,
// and localDevice must come from a trusted OS device identity adapter,
// never from the license, DAW state, or a user-supplied identifier.
Status verify(const std::uint8_t* bytes, std::size_t size,
              const TrustedKey* keys, std::size_t keyCount,
              const Id& product, const DeviceId& localDevice) noexcept;
}
