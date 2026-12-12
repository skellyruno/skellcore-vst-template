#include <SkellCore/License.h>
#include <openssl/evp.h>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
using namespace skell::license;
void require(bool b) { if (!b) { std::cerr << "license check failed\n"; std::exit(1); } }
int main() {
    using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
    using Context = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
    Key key(EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), EVP_PKEY_free);
    require(bool(key));
    TrustedKey trusted{7, {}};
    std::size_t n = trusted.key.size();
    require(EVP_PKEY_get_raw_public_key(key.get(), trusted.key.data(), &n) == 1 && n == 32);
    Id product{}; product[0] = 1;
    DeviceId device{}; device[0] = 2;
    std::array<std::uint8_t, licenseSize> blob{};
    const char magic[] = "SKELLIC1";
    std::copy_n(magic, 8, blob.begin());
    blob[11] = 7; blob[28] = 3;
    std::copy(product.begin(), product.end(), blob.begin() + 12);
    std::copy(device.begin(), device.end(), blob.begin() + 44);
    auto sign = [&] {
        Context ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
        require(bool(ctx));
        require(EVP_DigestSignInit(ctx.get(), nullptr, nullptr, nullptr, key.get()) == 1);
        std::size_t s = 64;
        require(EVP_DigestSign(ctx.get(), blob.data() + payloadSize, &s, blob.data(), payloadSize) == 1 && s == 64);
    };
    sign();
    auto verifyBlob = [&] { return verify(blob.data(), blob.size(), &trusted, 1, product, device); };
    require(verifyBlob() == Status::valid);
    for (std::size_t i = 0; i < blob.size(); ++i) {
        blob[i] ^= 1; require(verifyBlob() != Status::valid); blob[i] ^= 1;
    }
    for (std::size_t i = 0; i < blob.size(); ++i)
        require(verify(blob.data(), i, &trusted, 1, product, device) == Status::malformed);
    require(verify(blob.data(), blob.size()+1, &trusted, 1, product, device) == Status::malformed);
    require(verify(nullptr, blob.size(), &trusted, 1, product, device) == Status::malformed);
    auto otherDevice = device; otherDevice[1] = 9;
    require(verify(blob.data(), blob.size(), &trusted, 1, product, otherDevice) == Status::wrongDevice);
    auto otherProduct = product; otherProduct[1] = 9;
    require(verify(blob.data(), blob.size(), &trusted, 1, otherProduct, device) == Status::wrongProduct);
    require(verify(blob.data(), blob.size(), &trusted, 1, product, DeviceId{}) == Status::invalidIdentity);
    require(verify(blob.data(), blob.size(), nullptr, 0, product, device) == Status::unknownKey);
    auto other = trusted; other.id = 8;
    require(verify(blob.data(), blob.size(), &other, 1, product, device) == Status::unknownKey);
    other = trusted; other.key[0] ^= 1;
    require(verify(blob.data(), blob.size(), &other, 1, product, device) == Status::badSignature);
    TrustedKey duplicates[]{trusted, trusted};
    require(verify(blob.data(), blob.size(), duplicates, 2, product, device) == Status::unknownKey);
    blob[28] = 0; sign(); require(verifyBlob() == Status::invalidIdentity);
    std::cout << "Offline signature, mutation, length, device, product, and trust tests passed\n";
}
