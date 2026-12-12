#pragma once
#include <SkellCore/DeviceLicense.h>
#ifdef _WIN32
namespace skell::license {
using LicenseToken = std::array<std::uint8_t, licenseSize>;
struct ProtectedLicense { std::array<std::uint8_t,4096> bytes{}; std::size_t size{}; };
// User-scoped DPAPI. These helpers protect storage, not authorization.
// Always verifyBound after decrypting. Worker thread only.
bool protectLicense(const LicenseToken&, const Id&, ProtectedLicense&) noexcept;
bool unprotectLicense(const ProtectedLicense&, const Id&, LicenseToken&) noexcept;
// HKCU value per immutable product UUID; no write on read, no key creation.
bool saveLicense(const LicenseToken&, const Id&, const TrustedKey*, std::size_t, DeviceSigner&) noexcept;
bool loadLicense(const Id&, const TrustedKey*, std::size_t, DeviceSigner&, LicenseToken&) noexcept;
}
#endif
