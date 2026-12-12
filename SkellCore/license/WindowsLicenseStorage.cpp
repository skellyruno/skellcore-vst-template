#include <SkellCore/WindowsLicenseStorage.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dpapi.h>
#include <algorithm>
#include <cstring>

namespace skell::license {
namespace {
constexpr wchar_t path[] = L"Software\\Skelly\\LicenseV1";
std::array<wchar_t,33> name(const Id& id) noexcept {
    std::array<wchar_t,33> n{};
    constexpr wchar_t hex[] = L"0123456789abcdef";
    for (std::size_t i=0; i<id.size(); ++i) {
        n[2*i]=hex[id[i]>>4]; n[2*i+1]=hex[id[i]&15];
    }
    return n;
}
DATA_BLOB input(const std::uint8_t* bytes, std::size_t count) noexcept {
    return {static_cast<DWORD>(count), const_cast<BYTE*>(bytes)};
}
bool matches(const LicenseToken& token, const Id& product) noexcept {
    return std::any_of(product.begin(),product.end(),[](auto x){return x!=0;}) &&
        std::equal(product.begin(),product.end(),token.begin()+12);
}
void dispose(DATA_BLOB& b) noexcept {
    if (b.pbData) { SecureZeroMemory(b.pbData,b.cbData); LocalFree(b.pbData); }
}
}
bool protectLicense(const LicenseToken& token,const Id& product,ProtectedLicense& out) noexcept {
    out={}; if(!matches(token,product)) return false;
    auto in=input(token.data(),token.size()), entropy=input(product.data(),product.size());
    DATA_BLOB result{};
    const bool ok=CryptProtectData(&in,L"Skell License V1",&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&result)!=FALSE;
    const bool valid=ok && result.pbData && result.cbData>0 && result.cbData<=out.bytes.size();
    if(valid){out.size=result.cbData;std::copy_n(result.pbData,out.size,out.bytes.begin());}
    dispose(result);return valid;
}
bool unprotectLicense(const ProtectedLicense& blob,const Id& product,LicenseToken& out) noexcept {
    out={}; if(blob.size==0 || blob.size>blob.bytes.size()) return false;
    auto in=input(blob.bytes.data(),blob.size), entropy=input(product.data(),product.size());
    DATA_BLOB result{};
    const bool ok=CryptUnprotectData(&in,nullptr,&entropy,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&result)!=FALSE;
    LicenseToken candidate{};
    const bool valid=ok && result.pbData && result.cbData==candidate.size();
    if(valid)std::copy_n(result.pbData,candidate.size(),candidate.begin());
    dispose(result);
    if(!valid || !matches(candidate,product))return false;
    out=candidate;return true;
}
bool saveLicense(const LicenseToken& token,const Id& product,const TrustedKey* keys,std::size_t count,DeviceSigner& signer) noexcept {
    if(verifyBound(token.data(),token.size(),keys,count,product,signer)!=BoundStatus::valid)return false;
    ProtectedLicense sealed{}; if(!protectLicense(token,product,sealed))return false;
    HKEY h=nullptr;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,path,0,nullptr,REG_OPTION_NON_VOLATILE,KEY_SET_VALUE,nullptr,&h,nullptr)!=ERROR_SUCCESS)return false;
    const auto n=name(product);
    const auto result=RegSetValueExW(h,n.data(),0,REG_BINARY,sealed.bytes.data(),static_cast<DWORD>(sealed.size));
    RegCloseKey(h);return result==ERROR_SUCCESS;
}
bool loadLicense(const Id& product,const TrustedKey* keys,std::size_t count,DeviceSigner& signer,LicenseToken& out) noexcept {
    out={}; ProtectedLicense sealed{}; DWORD size=static_cast<DWORD>(sealed.bytes.size()),type=0;
    const auto n=name(product);
    if(RegGetValueW(HKEY_CURRENT_USER,path,n.data(),RRF_RT_REG_BINARY|RRF_ZEROONFAILURE,&type,sealed.bytes.data(),&size)!=ERROR_SUCCESS || type!=REG_BINARY || size>sealed.bytes.size())return false;
    sealed.size=size; LicenseToken candidate{};
    if(!unprotectLicense(sealed,product,candidate)||verifyBound(candidate.data(),candidate.size(),keys,count,product,signer)!=BoundStatus::valid)return false;
    out=candidate;return true;
}
}
#endif
