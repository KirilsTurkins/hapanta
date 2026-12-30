#include "standard/data/selector.hpp"
#include "standard/security/crypto.hpp"
#include "standard/security/curves.hpp"
#include "standard/security/rsa.hpp"

namespace hap::rt::lib {
namespace {
bool verify_signature(const V& key, const V& proof, std::string_view algorithm, size_t minimum,
                      bool certificate = false) {
    if (algorithm.size() != 5)
        return false;
    auto kind = algorithm.substr(0, 2);
    auto suffix = algorithm.substr(2);
    size_t width = suffix == "256" ? 32 : suffix == "384" ? 48 : suffix == "512" ? 64 : 0;
    if (!width || (kind != "ES" && kind != "RS" && kind != "PS"))
        return false;
    auto message = field(proof, "message"), signature = field(proof, "signature");
    auto data = crypto::input(message), sig = crypto::input(signature);
    Bytes digest(width);
    if (width == 32)
        digest_impl::digest<digest_impl::Sha2<256>>(data, digest.data());
    else if (width == 48)
        digest_impl::digest<digest_impl::Sha2<384>>(data, digest.data());
    else
        digest_impl::digest<digest_impl::Sha2<512>>(data, digest.data());
    if (kind == "ES") {
        auto x = field(key, "x"), y = field(key, "y");
        auto a = crypto::input(x), b = crypto::input(y);
        return (certificate || a.size() == (width == 64 ? 66 : width)) &&
               asymmetric::ecdsa(a, b, digest, sig);
    }
    auto n = field(key, "n"), e = field(key, "e");
    using enum asymmetric::RsaScheme;
    return asymmetric::rsa_verify(crypto::input(n), crypto::input(e), digest, sig, kind == "PS" ? pss : pkcs1,
                                  minimum);
}
} // namespace
// The standard library constructs this issuer-first list from the pinned
// root and the exact DER path after policy, EKU and revocation checks.
HAP_STD(x509,Chain) {
    auto proofs = items(field(b, "proofs"));
    if (proofs.empty() || proofs.size() > 16 || proofs.size() != items(field(b, "chain")).size())
        return flag(false);
    for (const auto& proof : proofs) {
        const auto key = field(proof, "key");
        if (!verify_signature(key, proof, string(field(key, "alg")), 256, true))
            return flag(false);
    }
    return flag(true);
}
HAP_STD(x509,Signature) {
    return flag(verify_signature(a, b, string(field(a, "alg")), 256, true));
}
HAP_STD(jwa,CheckSignature) {
    return flag(verify_signature(a, b, string(field(a, "alg")), 256));
}
HAP_STD(crypto,RsaVerify256) {
    return flag(verify_signature(a, b, "RS256", 128));
}
} // namespace hap::rt::lib
