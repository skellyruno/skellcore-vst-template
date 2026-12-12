#pragma once
#include <SkellCore/DeviceLicense.h>
#ifdef _WIN32
namespace skell::license {
enum class WindowsKeyProvider { platformTpm, software };
enum class WindowsKeyStatus { ready, invalidName, providerUnavailable, keyUnavailable, policyRejected };
// Current-user CNG key; use a trusted, stable profile-specific key name.
// Provision only after explicit activation action, never while restoring a DAW.
// No automatic fallback, overwrite, export or deletion. Not thread-safe;
// all methods, including destruction, are worker/control-thread only.
class WindowsDeviceSigner final : public DeviceSigner {
public:
    WindowsDeviceSigner() noexcept = default;
    ~WindowsDeviceSigner() override;
    WindowsDeviceSigner(const WindowsDeviceSigner&) = delete;
    WindowsDeviceSigner& operator=(const WindowsDeviceSigner&) = delete;
    WindowsKeyStatus open(WindowsKeyProvider, const wchar_t* name) noexcept;
    WindowsKeyStatus provision(WindowsKeyProvider, const wchar_t* name) noexcept;
    void close() noexcept;
    bool publicKey(DeviceKey&) noexcept override;
    bool sign(const std::uint8_t*, std::size_t, DeviceSignature&) noexcept override;
private:
    WindowsKeyStatus connect(WindowsKeyProvider, const wchar_t*, bool) noexcept;
    std::uintptr_t provider_{}, key_{};
};
}
#endif
