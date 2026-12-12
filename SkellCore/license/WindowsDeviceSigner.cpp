#include <SkellCore/WindowsDeviceSigner.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <ncrypt.h>
#include <openssl/evp.h>
#include <algorithm>
#include <cstring>

namespace skell::license {
namespace {
bool property(NCRYPT_HANDLE h, LPCWSTR name, DWORD& value) noexcept {
    DWORD actual = 0;
    value = 0;
    return NCryptGetProperty(h, name, reinterpret_cast<PBYTE>(&value),
                            sizeof(value), &actual, NCRYPT_SILENT_FLAG) == ERROR_SUCCESS
        && actual == sizeof(value);
}
bool setProperty(NCRYPT_HANDLE h, LPCWSTR name, DWORD value) noexcept {
    return NCryptSetProperty(h, name, reinterpret_cast<PBYTE>(&value),
                            sizeof(value), NCRYPT_PERSIST_FLAG | NCRYPT_SILENT_FLAG) == ERROR_SUCCESS;
}
bool validName(const wchar_t* name) noexcept {
    if (!name) return false;
    constexpr wchar_t prefix[] = L"SkellLicense.v1.";
    std::size_t length = 0;
    while (length <= 96 && name[length] != L'\0') {
        const auto c = name[length++];
        if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
              (c >= L'0' && c <= L'9') || c == L'.' || c == L'-')) return false;
    }
    if (length <= sizeof(prefix)/sizeof(wchar_t)-1 || length > 96) return false;
    return std::equal(prefix, prefix+sizeof(prefix)/sizeof(wchar_t)-1, name);
}
}
WindowsDeviceSigner::~WindowsDeviceSigner() { close(); }
void WindowsDeviceSigner::close() noexcept {
    if (key_) NCryptFreeObject(key_);
    if (provider_) NCryptFreeObject(provider_);
    key_ = provider_ = 0;
}
WindowsKeyStatus WindowsDeviceSigner::open(WindowsKeyProvider kind, const wchar_t* name) noexcept {
    return connect(kind, name, false);
}
WindowsKeyStatus WindowsDeviceSigner::provision(WindowsKeyProvider kind, const wchar_t* name) noexcept {
    return connect(kind, name, true);
}
WindowsKeyStatus WindowsDeviceSigner::connect(WindowsKeyProvider kind, const wchar_t* name, bool create) noexcept {
    close();
    if (!validName(name)) return WindowsKeyStatus::invalidName;
    if (kind != WindowsKeyProvider::platformTpm && kind != WindowsKeyProvider::software)
        return WindowsKeyStatus::providerUnavailable;
    const bool tpm = kind == WindowsKeyProvider::platformTpm;
    NCRYPT_PROV_HANDLE provider = 0;
    if (NCryptOpenStorageProvider(&provider, tpm ? MS_PLATFORM_CRYPTO_PROVIDER : MS_KEY_STORAGE_PROVIDER, 0) != ERROR_SUCCESS)
        return WindowsKeyStatus::providerUnavailable;
    provider_ = provider;
    DWORD implementation = 0;
    if (!property(provider_, NCRYPT_IMPL_TYPE_PROPERTY, implementation) ||
        !(implementation & (tpm ? NCRYPT_IMPL_HARDWARE_FLAG : NCRYPT_IMPL_SOFTWARE_FLAG))) {
        close(); return WindowsKeyStatus::policyRejected;
    }
    NCRYPT_KEY_HANDLE key = 0;
    const auto result = create
        ? NCryptCreatePersistedKey(provider_, &key, NCRYPT_ECDSA_P256_ALGORITHM, name, 0, NCRYPT_SILENT_FLAG)
        : NCryptOpenKey(provider_, &key, name, 0, NCRYPT_SILENT_FLAG);
    if (result != ERROR_SUCCESS) { close(); return WindowsKeyStatus::keyUnavailable; }
    key_ = key;
    if (create && (!setProperty(key_, NCRYPT_EXPORT_POLICY_PROPERTY, 0) ||
                   !setProperty(key_, NCRYPT_KEY_USAGE_PROPERTY, NCRYPT_ALLOW_SIGNING_FLAG) ||
                   NCryptFinalizeKey(key_, NCRYPT_SILENT_FLAG) != ERROR_SUCCESS)) {
        close(); return WindowsKeyStatus::policyRejected;
    }
    DWORD policy = 0, usage = 0;
    DeviceKey publicPart{};
    if (!property(key_, NCRYPT_EXPORT_POLICY_PROPERTY, policy) || policy != 0 ||
        !property(key_, NCRYPT_KEY_USAGE_PROPERTY, usage) || !(usage & NCRYPT_ALLOW_SIGNING_FLAG) ||
        !publicKey(publicPart)) {
        close(); return WindowsKeyStatus::policyRejected;
    }
    return WindowsKeyStatus::ready;
}
bool WindowsDeviceSigner::publicKey(DeviceKey& out) noexcept {
    out = {};
    if (!key_) return false;
    std::array<unsigned char, sizeof(BCRYPT_ECCKEY_BLOB)+64> blob{};
    DWORD actual = 0;
    if (NCryptExportKey(key_, 0, BCRYPT_ECCPUBLIC_BLOB, nullptr, blob.data(), static_cast<DWORD>(blob.size()),
                        &actual, NCRYPT_SILENT_FLAG) != ERROR_SUCCESS || actual != blob.size()) return false;
    BCRYPT_ECCKEY_BLOB header{};
    std::memcpy(&header, blob.data(), sizeof(header));
    if (header.dwMagic != BCRYPT_ECDSA_PUBLIC_P256_MAGIC || header.cbKey != 32) return false;
    DeviceKey candidate{};
    candidate.size = 65; candidate.bytes[0] = 4;
    std::copy_n(blob.begin()+sizeof(header), 64, candidate.bytes.begin()+1);
    DeviceId id{};
    if (!deriveDeviceId(candidate, id)) return false;
    out = candidate; return true;
}
bool WindowsDeviceSigner::sign(const std::uint8_t* msg, std::size_t length, DeviceSignature& out) noexcept {
    out = {};
    if (!key_ || !msg || length == 0 || length > 4096) return false;
    std::array<unsigned char, 32> digest{};
    unsigned digestSize = 0;
    if (EVP_Digest(msg, length, digest.data(), &digestSize, EVP_sha256(), nullptr) != 1 ||
        digestSize != digest.size()) return false;
    DeviceSignature candidate{};
    DWORD actual = 0;
    if (NCryptSignHash(key_, nullptr, digest.data(), static_cast<DWORD>(digest.size()), candidate.data(),
                       static_cast<DWORD>(candidate.size()), &actual, NCRYPT_SILENT_FLAG) != ERROR_SUCCESS ||
        actual != candidate.size()) return false;
    out = candidate; return true;
}
}
#endif
