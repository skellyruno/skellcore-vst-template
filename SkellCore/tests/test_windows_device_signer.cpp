#include <SkellCore/WindowsDeviceSigner.h>
#include <SkellCore/ActivationProof.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ncrypt.h>
#include <bcrypt.h>
#include <objbase.h>
#include <iostream>
#include <string>
using namespace skell::license;
int main(int argc, char** argv) {
    const bool tpm = argc == 2 && std::string(argv[1]) == "--tpm";
    if (argc > 2 || (argc == 2 && !tpm)) return 1;
    GUID id{};
    if (CoCreateGuid(&id) != S_OK) return 1;
    wchar_t uuid[40]{};
    if (!StringFromGUID2(id, uuid, 40)) return 1;
    std::wstring name = L"SkellLicense.v1.QA.";
    for (wchar_t c : std::wstring(uuid)) if (c != L'{' && c != L'}') name += c;
    auto kind = tpm ? WindowsKeyProvider::platformTpm : WindowsKeyProvider::software;
    // Delete only this test's unique container, never a real user's key.
    struct Cleanup {
        std::wstring name; bool tpm;
        ~Cleanup() {
            NCRYPT_PROV_HANDLE p = 0; NCRYPT_KEY_HANDLE k = 0;
            if (NCryptOpenStorageProvider(&p, tpm ? MS_PLATFORM_CRYPTO_PROVIDER : MS_KEY_STORAGE_PROVIDER, 0) == ERROR_SUCCESS) {
                if (NCryptOpenKey(p, &k, name.c_str(), 0, NCRYPT_SILENT_FLAG) == ERROR_SUCCESS) {
                    if (NCryptDeleteKey(k, NCRYPT_SILENT_FLAG) != ERROR_SUCCESS) NCryptFreeObject(k);
                }
                NCryptFreeObject(p);
            }
        }
    } cleanup{name,tpm};
    WindowsDeviceSigner first, second;
    if (first.open(kind,name.c_str()) == WindowsKeyStatus::ready) return 1;
    auto created = first.provision(kind,name.c_str());
    if (created != WindowsKeyStatus::ready) {
        std::cerr << "provider/policy failure " << static_cast<int>(created) << "\n";
        return 1;
    }
    DeviceKey a{}, b{};
    if (!first.publicKey(a)) return 1;
    if (second.provision(kind,name.c_str()) == WindowsKeyStatus::ready) return 1;
    first.close();
    if (second.open(kind,name.c_str()) != WindowsKeyStatus::ready ||
        !second.publicKey(b) || a.size != b.size || a.bytes != b.bytes) return 1;
    Id owner{}, product{}; ActivationNonce nonce{};
    owner.fill(1); product.fill(2); nonce.fill(3);
    ActivationProof proof{};
    if (!makeActivationProof(owner,product,nonce,second,proof)) return 1;
    // Verify private export is denied by the actual provider.
    NCRYPT_PROV_HANDLE p = 0; NCRYPT_KEY_HANDLE k = 0;
    if (NCryptOpenStorageProvider(&p,tpm ? MS_PLATFORM_CRYPTO_PROVIDER : MS_KEY_STORAGE_PROVIDER,0) != ERROR_SUCCESS) return 1;
    if (NCryptOpenKey(p,&k,name.c_str(),0,NCRYPT_SILENT_FLAG) != ERROR_SUCCESS) {NCryptFreeObject(p);return 1;}
    DWORD size = 0;
    const auto result = NCryptExportKey(k,0,BCRYPT_ECCPRIVATE_BLOB,nullptr,nullptr,0,&size,NCRYPT_SILENT_FLAG);
    NCryptFreeObject(k);NCryptFreeObject(p);
    if (result == ERROR_SUCCESS) return 1;
    std::cout << "Windows provider persistence, signature, no-overwrite and private export denial passed\n";
}
