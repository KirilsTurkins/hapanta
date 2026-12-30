#include "standard/data/selector.hpp"
#include "standard/security/crypto.hpp"
#include <wincrypt.h>
#include <cstring>

#pragma comment(lib, "crypt32.lib")

namespace hap::rt::lib {
namespace {
using namespace crypto;
struct Trust {
    HCERTSTORE roots = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_CREATE_NEW_FLAG, nullptr);
    HCERTSTORE extra = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_CREATE_NEW_FLAG, nullptr);
    HCERTCHAINENGINE engine{};
    PCCERT_CONTEXT leaf{};
    PCCERT_CHAIN_CONTEXT chain{};
    ~Trust() {
        if (chain)
            CertFreeCertificateChain(chain);
        if (leaf)
            CertFreeCertificateContext(leaf);
        if (engine)
            CertFreeCertificateChainEngine(engine);
        if (extra)
            CertCloseStore(extra, 0);
        if (roots)
            CertCloseStore(roots, 0);
    }
};
bool add(HCERTSTORE store, Input der) {
    return CertAddEncodedCertificateToStore(store, X509_ASN_ENCODING, der.data(), length(der),
                                            CERT_STORE_ADD_NEW, nullptr) != FALSE;
}
bool same(PCCERT_CONTEXT cert, Input der) {
    return cert->cbCertEncoded == der.size() && std::memcmp(cert->pbCertEncoded, der.data(), der.size()) == 0;
}
} // namespace

// Validate the exact path that Hapanta checked for policies and revocation.
// Neither implicit trust anchors nor downloaded issuers are admissible.
HAP_STD(x509,Chain) {
    const auto root = field(b, "root");
    const auto certs = items(field(b, "chain"));
    const auto seconds = count(field(b, "now"));
    auto purpose = string(field(b, "purpose"));
    if (certs.empty() || certs.size() > 16 || seconds > 253402300799ULL || purpose.empty() ||
        purpose.find_first_not_of("0123456789.") != std::string::npos)
        return flag(false);
    Trust trust;
    if (!trust.roots || !trust.extra || !add(trust.roots, input(root)))
        return flag(false);
    for (size_t i = 0; i + 1 < certs.size(); ++i)
        if (!add(trust.extra, input(certs[i])))
            return flag(false);
    auto leaf = input(certs.back());
    trust.leaf = CertCreateCertificateContext(X509_ASN_ENCODING, leaf.data(), length(leaf));
    CERT_CHAIN_ENGINE_CONFIG config{};
    config.cbSize = sizeof(config);
    config.hExclusiveRoot = trust.roots;
    if (!trust.leaf || !CertCreateCertificateChainEngine(&config, &trust.engine))
        return flag(false);
    ULARGE_INTEGER ticks{};
    ticks.QuadPart = (11644473600ULL + seconds) * 10000000ULL;
    FILETIME when{ticks.LowPart, ticks.HighPart};
    CERT_CHAIN_PARA params{};
    params.cbSize = sizeof(params);
    auto usage = purpose.data();
    params.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND;
    params.RequestedUsage.Usage = {1, &usage};
    constexpr DWORD options = CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL | CERT_CHAIN_DISABLE_AIA |
                              CERT_CHAIN_DISABLE_AUTH_ROOT_AUTO_UPDATE;
    if (!CertGetCertificateChain(trust.engine, trust.leaf, &when, trust.extra, &params, options, nullptr,
                                 &trust.chain) ||
        trust.chain->TrustStatus.dwErrorStatus || trust.chain->cChain != 1)
        return flag(false);
    const auto path = trust.chain->rgpChain[0];
    if (path->cElement != certs.size() + 1 ||
        !same(path->rgpElement[certs.size()]->pCertContext, input(root)))
        return flag(false);
    for (size_t i = 0; i < certs.size(); ++i)
        if (!same(path->rgpElement[i]->pCertContext, input(certs[certs.size() - 1 - i])))
            return flag(false);
    CERT_CHAIN_POLICY_PARA policy{};
    policy.cbSize = sizeof(policy);
    CERT_CHAIN_POLICY_STATUS status{};
    status.cbSize = sizeof(status);
    return flag(CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_BASE, trust.chain, &policy, &status) &&
                !status.dwError);
}

} // namespace hap::rt::lib
