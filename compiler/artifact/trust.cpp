#include "artifact/trust_windows.hpp"

#include <memory>

namespace hap::artifact {
namespace {
constexpr DWORD encoding = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
using Certificate = std::unique_ptr<const CERT_CONTEXT, decltype(&CertFreeCertificateContext)>;
using Chain = std::unique_ptr<const CERT_CHAIN_CONTEXT, decltype(&CertFreeCertificateChain)>;
using Message = std::unique_ptr<void, decltype(&CryptMsgClose)>;
struct Store {
    HCERTSTORE handle;
    ~Store() {
        if (handle)
            CertCloseStore(handle, 0);
    }
};
[[noreturn]] void reject(const char* reason) {
    throw std::invalid_argument(std::string("release signature: ") + reason);
}
std::string identity(PCCERT_CONTEXT leaf) {
    return hex(sha256({leaf->pbCertEncoded, leaf->cbCertEncoded}));
}
Chain check(PCCERT_CONTEXT leaf, HCERTCHAINENGINE engine) {
    CERT_CHAIN_PARA params{};
    params.cbSize = sizeof(params);
    char purpose[] = szOID_PKIX_KP_CODE_SIGNING;
    char* usages[] = {purpose};
    params.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND;
    params.RequestedUsage.Usage.cUsageIdentifier = 1;
    params.RequestedUsage.Usage.rgpszUsageIdentifier = usages;
    PCCERT_CHAIN_CONTEXT handle = nullptr;
    // The local store and its cached revocation evidence determine trust.
    // An unavailable or stale required check fails closed while offline.
    constexpr DWORD flags = CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL | CERT_CHAIN_REVOCATION_CHECK_CACHE_ONLY |
                            CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT |
                            CERT_CHAIN_DISABLE_AUTH_ROOT_AUTO_UPDATE;
    if (!CertGetCertificateChain(engine, leaf, nullptr, leaf->hCertStore, &params, flags, nullptr, &handle))
        reject("cannot build offline publisher chain");
    Chain chain(handle, CertFreeCertificateChain);
    CERT_CHAIN_POLICY_PARA policy{};
    policy.cbSize = sizeof(policy);
    CERT_CHAIN_POLICY_STATUS status{};
    status.cbSize = sizeof(status);
    if (!CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_AUTHENTICODE, chain.get(), &policy, &status) ||
        status.dwError || chain->TrustStatus.dwErrorStatus || !chain->cChain)
        reject("publisher is not trusted for code signing with current offline revocation evidence");
    return chain;
}
void algorithm(View body, View signature) {
    Message msg(CryptMsgOpenToDecode(encoding, CMSG_DETACHED_FLAG, 0, 0, nullptr, nullptr), CryptMsgClose);
    // CryptSignMessage produces a complete ContentInfo envelope. Ask
    // Windows to decode that header before checking its inner type.
    DWORD type = 0, size = sizeof(type);
    if (!msg || !CryptMsgUpdate(msg.get(), signature.data(), narrow(signature.size()), TRUE) ||
        !CryptMsgUpdate(msg.get(), body.data(), narrow(body.size()), TRUE) ||
        !CryptMsgGetParam(msg.get(), CMSG_TYPE_PARAM, 0, &type, &size) || type != CMSG_SIGNED)
        reject("invalid detached signed message");
    DWORD count = 0;
    size = sizeof(count);
    if (!CryptMsgGetParam(msg.get(), CMSG_SIGNER_COUNT_PARAM, 0, &count, &size) || count != 1)
        reject("expected a single detached signer");
    size = 0;
    if (!CryptMsgGetParam(msg.get(), CMSG_SIGNER_HASH_ALGORITHM_PARAM, 0, nullptr, &size) ||
        size < sizeof(CRYPT_ALGORITHM_IDENTIFIER) || size > 4096)
        reject("invalid signer digest");
    Bytes storage(size);
    if (!CryptMsgGetParam(msg.get(), CMSG_SIGNER_HASH_ALGORITHM_PARAM, 0, storage.data(), &size))
        reject("cannot verify signer algorithm");
    const auto* alg = reinterpret_cast<const CRYPT_ALGORITHM_IDENTIFIER*>(storage.data());
    if (!alg->pszObjId || std::string_view(alg->pszObjId) != szOID_NIST_sha256)
        reject("expected SHA-256");
}
} // namespace

Signer authenticate(View body, View detached) {
    return certificates::authenticate(body, detached, nullptr);
}

Signer certificates::authenticate(View body, View detached, HCERTCHAINENGINE engine) {
    if (detached.empty() || detached.size() > 1024 * 1024)
        reject("invalid signature size");
    algorithm(body, detached);
    CRYPT_VERIFY_MESSAGE_PARA params{};
    params.cbSize = sizeof(params);
    params.dwMsgAndCertEncodingType = encoding;
    const BYTE* buffers[] = {body.data()};
    DWORD sizes[] = {narrow(body.size())};
    PCCERT_CONTEXT handle = nullptr;
    if (!CryptVerifyDetachedMessageSignature(&params, 0, detached.data(), narrow(detached.size()), 1, buffers,
                                             sizes, &handle) ||
        !handle)
        reject("signature did not verify");
    Certificate leaf(handle, CertFreeCertificateContext);
    (void)check(leaf.get(), engine);
    // The Windows signing tool selects a certificate by its store
    // thumbprint. Trust and identity checks above use the full certificate.
    BYTE thumb[20]{};
    DWORD size = sizeof(thumb);
    if (!CertGetCertificateContextProperty(leaf.get(), CERT_SHA1_HASH_PROP_ID, thumb, &size) ||
        size != sizeof(thumb))
        reject("cannot identify signing certificate");
    Signer result{identity(leaf.get()), {}};
    constexpr char digits[] = "0123456789abcdef";
    for (auto v : thumb) {
        result.thumbprint += digits[v >> 4];
        result.thumbprint += digits[v & 15];
    }
    return result;
}

Bytes sign(View body, std::string_view fingerprint) {
    if (fingerprint.size() != 64 || fingerprint.find_first_not_of("0123456789abcdef") != fingerprint.npos)
        reject("expected lowercase SHA-256 certificate fingerprint");
    Store store{CertOpenStore(
        CERT_STORE_PROV_SYSTEM_W, 0, 0,
        CERT_SYSTEM_STORE_CURRENT_USER | CERT_STORE_OPEN_EXISTING_FLAG | CERT_STORE_READONLY_FLAG, L"MY")};
    if (!store.handle)
        reject("cannot open the current user's certificate store");
    PCCERT_CONTEXT match = nullptr;
    while ((match = CertEnumCertificatesInStore(store.handle, match)) != nullptr)
        if (identity(match) == fingerprint)
            break;
    if (!match)
        reject("signing certificate not found in CurrentUser/My");
    Certificate leaf(match, CertFreeCertificateContext);
    return certificates::sign(body, leaf.get(), nullptr);
}

Bytes certificates::sign(View body, PCCERT_CONTEXT leaf, HCERTCHAINENGINE engine) {
    const auto chain = check(leaf, engine);
    const auto& path = *chain->rgpChain[0];
    std::vector<PCCERT_CONTEXT> certificates{leaf};
    for (DWORD i = 1; i + 1 < path.cElement; ++i)
        certificates.push_back(path.rgpElement[i]->pCertContext);
    char digest[] = szOID_NIST_sha256;
    CRYPT_SIGN_MESSAGE_PARA params{};
    params.cbSize = sizeof(params);
    params.dwMsgEncodingType = encoding;
    params.pSigningCert = leaf;
    params.HashAlgorithm.pszObjId = digest;
    params.cMsgCert = narrow(certificates.size());
    params.rgpMsgCert = certificates.data();
    params.dwFlags = CRYPT_MESSAGE_SILENT_KEYSET_FLAG;
    const BYTE* buffers[] = {body.data()};
    DWORD sizes[] = {narrow(body.size())};
    DWORD size = 0;
    if (!CryptSignMessage(&params, TRUE, 1, buffers, sizes, nullptr, &size) || !size || size > 1024 * 1024)
        reject("cannot sign using the selected Windows key");
    Bytes signature(size);
    if (!CryptSignMessage(&params, TRUE, 1, buffers, sizes, signature.data(), &size))
        reject("signing failed");
    signature.resize(size);
    if (certificates::authenticate(body, signature, engine).fingerprint != identity(leaf))
        reject("unexpected signer");
    return signature;
}
} // namespace hap::artifact
