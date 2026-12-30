#include "artifact/trust_windows.hpp"

#include <ncrypt.h>
#include <iostream>

namespace {
using namespace hap::artifact;

void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(std::string(message) + " (Windows " + std::to_string(GetLastError()) + ")");
}

template <class F> void reject(F action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("accepted an untrusted release signature");
}

// An unnamed CNG key and an exclusive in-memory chain engine. The test
// never modifies user or machine stores, or opens a publisher's key.
struct Fixture {
    NCRYPT_PROV_HANDLE provider{};
    NCRYPT_KEY_HANDLE key{};
    PCCERT_CONTEXT certificate{};
    HCERTSTORE roots{};
    HCERTCHAINENGINE engine{};
    ~Fixture() {
        if (engine)
            CertFreeCertificateChainEngine(engine);
        if (roots)
            CertCloseStore(roots, 0);
        if (certificate)
            CertFreeCertificateContext(certificate);
        if (key)
            NCryptFreeObject(key);
        if (provider)
            NCryptFreeObject(provider);
    }
    void prepare() {
        require(NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0) == ERROR_SUCCESS,
                "provider");
        require(NCryptCreatePersistedKey(provider, &key, NCRYPT_RSA_ALGORITHM, nullptr, 0, 0) ==
                    ERROR_SUCCESS,
                "ephemeral key");
        require(NCryptFinalizeKey(key, NCRYPT_SILENT_FLAG) == ERROR_SUCCESS, "finish key");
        BYTE name[512]{};
        DWORD size = sizeof(name);
        require(CertStrToNameW(X509_ASN_ENCODING, L"CN=Hapanta memory fixture", CERT_X500_NAME_STR, nullptr,
                               name, &size, nullptr) != FALSE,
                "subject");
        CERT_NAME_BLOB subject{size, name};
        char rsa[] = szOID_RSA_SHA256RSA;
        CRYPT_ALGORITHM_IDENTIFIER algorithm{rsa, {}};
        certificate = CertCreateSelfSignCertificate(key, &subject, CERT_CREATE_SELFSIGN_NO_KEY_INFO, nullptr,
                                                    &algorithm, nullptr, nullptr, nullptr);
        require(certificate != nullptr, "self-signed certificate");
        CERT_KEY_CONTEXT association{};
        association.cbSize = sizeof(association);
        association.hNCryptKey = key;
        association.dwKeySpec = CERT_NCRYPT_KEY_SPEC;
        require(CertSetCertificateContextProperty(certificate, CERT_KEY_CONTEXT_PROP_ID, 0, &association) !=
                    FALSE,
                "associate ephemeral key");
        key = 0; // the certificate owns the associated handle
        roots = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, nullptr);
        require(roots &&
                    CertAddEncodedCertificateToStore(roots, X509_ASN_ENCODING, certificate->pbCertEncoded,
                                                     certificate->cbCertEncoded, CERT_STORE_ADD_NEW, nullptr),
                "in-memory roots");
        CERT_CHAIN_ENGINE_CONFIG config{};
        config.cbSize = sizeof(config);
        config.hExclusiveRoot = roots;
        config.dwFlags = CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL;
        require(CertCreateCertificateChainEngine(&config, &engine) != FALSE, "in-memory chain engine");
    }
};
} // namespace

int main() try {
    Fixture f;
    f.prepare();
    const auto body = view("a release payload");
    auto signature = certificates::sign(body, f.certificate, f.engine);
    const auto signer = certificates::authenticate(body, signature, f.engine);
    require(signer.fingerprint == hex(sha256({f.certificate->pbCertEncoded, f.certificate->cbCertEncoded})) &&
                signer.thumbprint.size() == 40,
            "publisher identity");
    reject([&] { (void)authenticate(body, signature); });
    reject([&] { (void)certificates::authenticate(view("changed payload"), signature, f.engine); });
    signature.pop_back();
    reject([&] { (void)certificates::authenticate(body, signature, f.engine); });
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
