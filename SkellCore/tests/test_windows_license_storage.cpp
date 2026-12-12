#include <SkellCore/WindowsLicenseStorage.h>
#include <algorithm>
#include <iostream>
using namespace skell::license;
int main() {
    Id product{};product[0]=1;
    LicenseToken token{},out{};
    std::copy(product.begin(),product.end(),token.begin()+12);
    ProtectedLicense sealed{};
    if(!protectLicense(token,product,sealed)||!unprotectLicense(sealed,product,out)||out!=token)return 1;
    auto wrong=product;wrong[1]=1;
    if(unprotectLicense(sealed,wrong,out)||out!=LicenseToken{})return 1;
    auto bad=sealed;bad.bytes[bad.size/2]^=1;
    if(unprotectLicense(bad,product,out)||out!=LicenseToken{})return 1;
    bad=sealed;bad.size=bad.bytes.size()+1;
    if(unprotectLicense(bad,product,out)||out!=LicenseToken{})return 1;
    if(protectLicense(token,wrong,bad)||bad.size!=0)return 1;
    std::cout<<"DPAPI seal/unseal, wrong product, tampering, size rejection passed\n";
}
