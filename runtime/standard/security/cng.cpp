#include "standard/security/cipher.hpp"

namespace hap::rt::lib::crypto {
namespace {
struct Key {
    BCRYPT_KEY_HANDLE handle = nullptr;
    Key(BCRYPT_ALG_HANDLE algorithm, Input material) {
        uint8_t empty = 0;
        require(BCryptGenerateSymmetricKey(algorithm, &handle, nullptr, 0,
                                           material.empty() ? &empty : pointer(material), length(material),
                                           0) >= 0,
                "system key provider unavailable");
    }
    ~Key() {
        BCryptDestroyKey(handle);
    }
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;
};

} // namespace
bool authenticated(bool aes, Input key, Input nonce, Input aad, Input data, Mutable out, Input expected,
                   Mutable generated) {
    constexpr size_t tag_size = 16;
    const auto size = length(data);
    Key session(aes ? BCRYPT_AES_GCM_ALG_HANDLE : BCRYPT_CHACHA20_POLY1305_ALG_HANDLE, key);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO auth;
    BCRYPT_INIT_AUTH_MODE_INFO(auth);
    auth.pbNonce = pointer(nonce);
    auth.cbNonce = length(nonce);
    auth.pbAuthData = pointer(aad);
    auth.cbAuthData = length(aad);
    auth.cbTag = tag_size;
    // A null output asks CNG for the size. Even an empty message must check its tag.
    uint8_t empty = 0;
    auto source = data.empty() ? &empty : pointer(data);
    ULONG written = 0;
    if (!expected.empty()) {
        auth.pbTag = pointer(expected);
        auto status = BCryptDecrypt(session.handle, source, size, &auth, nullptr, 0,
                                    size ? out.data() : &empty, size, &written, 0);
        if (status < 0 || written != size) {
            if (size)
                erase(out.data(), size);
            if (status == static_cast<NTSTATUS>(0xc000a002))
                return false;
            throw std::invalid_argument("system AEAD decryption failed");
        }
        return true;
    }
    auth.pbTag = generated.data();
    require(BCryptEncrypt(session.handle, source, size, &auth, nullptr, 0, size ? out.data() : &empty, size,
                          &written, 0) >= 0 &&
                written == size,
            "system AEAD encryption failed");
    return true;
}
void cmac(Input key, Input message, Mutable mac) {
    require(BCryptHash(BCRYPT_AES_CMAC_ALG_HANDLE, pointer(key), length(key), pointer(message),
                       length(message), mac.data(), length(mac)) >= 0,
            "system AES-CMAC unavailable");
}
void encrypt_blocks(Input key, Input blocks, Mutable result) {
    Key session(BCRYPT_AES_ECB_ALG_HANDLE, key);
    ULONG written = 0;
    require(BCryptEncrypt(session.handle, pointer(blocks), length(blocks), nullptr, nullptr, 0, result.data(),
                          length(result), &written, 0) >= 0 &&
                written == result.size(),
            "system AES encryption unavailable");
}
} // namespace hap::rt::lib::crypto
