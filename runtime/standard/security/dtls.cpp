#include "standard/security/crypto.hpp"
#include "standard/security/security.hpp"

#include <array>
#include <cstring>

namespace hap::rt::lib {
namespace {
using namespace crypto;
struct Ephemeral final : Opaque {
    BCRYPT_KEY_HANDLE key{};
    ~Ephemeral() override {
        if (key)
            BCryptDestroyKey(key);
    }
};
struct PublicBlob {
    BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDH_PUBLIC_P256_MAGIC, 32};
    uint8_t xy[64]{};
};
struct Agreement {
    BCRYPT_SECRET_HANDLE value{};
    ~Agreement() {
        if (value)
            BCryptDestroySecret(value);
    }
};
} // namespace

HAP_STD(dtls,Generate) {
    (void)handle<Entropy>(a);
    auto local = std::make_shared<Ephemeral>();
    Bytes random(40);
    if (!random_bytes(random) ||
        BCryptGenerateKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, &local->key, 256, 0) < 0 ||
        BCryptFinalizeKeyPair(local->key, 0) < 0)
        return outcome("unavailable");
    PublicBlob blob;
    ULONG n{};
    if (BCryptExportKey(local->key, nullptr, BCRYPT_ECCPUBLIC_BLOB, reinterpret_cast<PUCHAR>(&blob),
                        sizeof(blob), &n, 0) < 0 ||
        n != sizeof(blob))
        return outcome("unavailable");
    Bytes share{4};
    share.insert(share.end(), std::begin(blob.xy), std::end(blob.xy));
    return tag("generated", record({{"key", resource(local)},
                                    {"share", output(std::move(share))},
                                    {"random", output(std::move(random))}}));
}

HAP_STD(dtls,Agree) {
    const auto local = handle<Ephemeral>(a);
    const auto share = input(b);
    if (share.size() != 65 || share.front() != 4)
        return invalid();
    PublicBlob blob;
    std::memcpy(blob.xy, share.data() + 1, sizeof(blob.xy));
    Ephemeral remote;
    Agreement secret;
    // Leave point validation enabled on import. CNG's raw agreement is little endian.
    if (BCryptImportKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &remote.key,
                            reinterpret_cast<PUCHAR>(&blob), sizeof(blob), 0) < 0 ||
        BCryptSecretAgreement(local->key, remote.key, &secret.value, 0) < 0)
        return invalid();
    Bytes result(32);
    ULONG n{};
    if (BCryptDeriveKey(secret.value, BCRYPT_KDF_RAW_SECRET, nullptr, result.data(), 32, &n, 0) < 0 ||
        n != 32)
        return outcome("unavailable");
    std::reverse(result.begin(), result.end());
    return tag("bytes", output(std::move(result)));
}

} // namespace hap::rt::lib
