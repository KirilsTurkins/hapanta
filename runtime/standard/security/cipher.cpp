#include "standard/security/cipher.hpp"
namespace hap::rt::lib {
namespace {
using namespace crypto;
V aead(const V& params, Input data, bool open, bool aes) {
    constexpr size_t tag_size = 16;
    const auto k = field(params, "key"), n = field(params, "nonce"), ad = field(params, "aad");
    const auto key = input(k), nonce = input(n), aad = input(ad);
    require((aes ? (key.size() == 16 || key.size() == 24 || key.size() == 32) : key.size() == 32) &&
                nonce.size() == 12,
            "invalid AEAD key or nonce size");
    require(data.size() <= UINT32_MAX && aad.size() <= UINT32_MAX,
            "cryptographic input exceeds the host limit");
    auto mac = open ? field(params, "tag") : V{};
    auto expected = open ? input(mac) : Input{};
    require(!open || expected.size() == tag_size, "invalid AEAD tag length");
    Bytes out(data.size() + (open ? 0 : tag_size));
    auto target = Mutable(out).first(data.size());
    auto generated = open ? Mutable{} : Mutable(out).last(tag_size);
    if (!authenticated(aes, key, nonce, aad, data, target, expected, generated)) {
        erase(out.data(), out.size());
        return invalid();
    }
    return open ? tag("bytes", output(std::move(out))) : output(std::move(out));
}
} // namespace
HAP_STD(crypto,Seal) {
    return aead(a, input(b), false, false);
}
HAP_STD(crypto,Open) {
    return aead(a, input(b), true, false);
}

HAP_STD(crypto,GcmSeal) {
    return aead(a, input(b), false, true);
}
HAP_STD(crypto,GcmOpen) {
    return aead(a, input(b), true, true);
}

HAP_STD(dtls,Encrypt) {
    return aead(a, input(b), false, true);
}
HAP_STD(dtls,Decrypt) {
    return aead(a, input(b), true, true);
}

HAP_STD(crypto,AesCmac) {
    auto key = input(a);
    require(key.size() == 16, "AES-128-CMAC requires a 16-byte key");
    Bytes result(16);
    cmac(key, input(b), result);
    return output(std::move(result));
}
HAP_STD(crypto,AesBlocks){
    const auto key = input(a), blocks = input(b);
    require((key.size() == 16 || key.size() == 32) && blocks.size() % 16 == 0,
            "invalid AES-128 or AES-256 key or block length");
    Bytes result(blocks.size());
    if (!blocks.empty())
        encrypt_blocks(key, blocks, result);
    return output(std::move(result));
}
} // namespace hap::rt::lib
