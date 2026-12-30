#include "standard/security/security.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#include "standard/security/crypto.hpp"
#ifdef _WIN32

#include <bcrypt.h>
#include <wincred.h>
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "advapi32.lib")
#endif

namespace hap::rt::lib {
namespace {
struct Vault final : Opaque {
    std::string target;
};
#ifdef _WIN32
struct Credential {
    PCREDENTIALW data = nullptr;
    ~Credential() {
        if (data) {
            if (data->CredentialBlob)
                crypto::erase(data->CredentialBlob, data->CredentialBlobSize);
            CredFree(data);
        }
    }
};
#endif
} // namespace
void Secret::clear() noexcept {
    std::lock_guard lock(guard);
    if (!data.empty())
        crypto::erase(data.data(), data.size());
    data.clear();
}
#ifdef _WIN32
bool random_bytes(std::span<unsigned char> data) {
    return data.empty() ||
           (data.size() <= ULONG_MAX && BCryptGenRandom(nullptr, data.data(), static_cast<ULONG>(data.size()),
                                                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0);
}
#endif
std::string random_hex(size_t size) {
    std::vector<unsigned char> raw(size);
    crypto::Wipe wipe{raw.data(), raw.size()};
    require(random_bytes(raw), "system entropy unavailable");
    std::string out;
    out.reserve(2 * size);
    for (auto v : raw) {
        out += "0123456789abcdef"[v >> 4];
        out += "0123456789abcdef"[v & 15];
    }
    return out;
}
#ifdef _WIN32
std::shared_ptr<Secret> credential(const std::string& target) {
    Credential cred;
    if (!CredReadW(wide(target).c_str(), CRED_TYPE_GENERIC, 0, &cred.data) || !cred.data->CredentialBlobSize)
        return nullptr;
    auto secret = std::make_shared<Secret>();
    auto data = cred.data->CredentialBlob;
    secret->data.assign(data, data + cred.data->CredentialBlobSize);
    return secret;
}
#endif
HAP_GRANT(entropy) {
    bare(value);
    return resource(std::make_shared<Entropy>());
}
HAP_GRANT(vault) {
    require(!value.empty(), "vault requires a credential target");
    auto vault = std::make_shared<Vault>();
    vault->target = value;
    return resource(vault);
}
#ifdef _WIN32
// One OS primitive for the digest widths used by standard packages.
// The caller chooses the protocol and owns any truncation or formatting.
HAP_STD(crypto,Digest) {
    auto code = count(a);
    auto input = octet_view(b);
    require(input.size() <= ULONG_MAX, "digest input too large");
    BCRYPT_ALG_HANDLE algorithm;
    ULONG size;
    switch (code) {
    case 1:
        algorithm = BCRYPT_SHA1_ALG_HANDLE;
        size = 20;
        break;
    case 5:
        algorithm = BCRYPT_MD5_ALG_HANDLE;
        size = 16;
        break;
    case 256:
        algorithm = BCRYPT_SHA256_ALG_HANDLE;
        size = 32;
        break;
    case 512:
        algorithm = BCRYPT_SHA512_ALG_HANDLE;
        size = 64;
        break;
    default:
        throw std::invalid_argument("unsupported digest");
    }
    Bytes result(size);
    if (BCryptHash(algorithm, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char*>(input.data())),
                   static_cast<ULONG>(input.size()), result.data(), size) < 0)
        return outcome("unavailable");
    return tag("bytes", stored(Kind::u8, std::move(result), vector_shape(size)));
}
#endif
HAP_STD(entropy,Read) {
    (void)handle<Entropy>(a);
    const auto n = count(b);
    require(n <= 65536, "entropy read exceeds the host limit");
    Bytes data(n);
    if (!random_bytes(data)) {
        if (n)
            crypto::erase(data.data(), n);
        return outcome("unavailable");
    }
    return tag("bytes", stored(Kind::u8, std::move(data), vector_shape(n)));
}
HAP_STD(secret,WithSecret) {
    auto vault = handle<Vault>(a);
    if (string(field(b, "name")) != vault->target)
        return outcome("unavailable");
    Borrow scope;
    auto secret = credential(vault->target);
    if (!secret)
        return outcome("unavailable");
    secret->life = scope.life;
    struct Release {
        std::shared_ptr<Secret> value;
        ~Release() {
            value->life->live = false;
            value->clear();
        }
    } release{secret};
    return run(field(b, "run"), resource(secret), site);
}
} // namespace hap::rt::lib
