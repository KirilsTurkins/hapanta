#include "standard/network/network.hpp"
#include "standard/network/development_tls.hpp"
#include "standard/security/security.hpp"
#pragma comment(lib, "ncrypt.lib")
#pragma comment(lib, "crypt32.lib")

namespace hap::rt::lib::net {
namespace {
struct Key {
    NCRYPT_HANDLE handle{};
    ~Key() {
        if (handle)
            NCryptFreeObject(handle);
    }
};
struct Encoded {
    BYTE* bytes{};
    DWORD size{};
    Encoded(LPCSTR type, const void* source) {
        if (!CryptEncodeObjectEx(X509_ASN_ENCODING, type, source, CRYPT_ENCODE_ALLOC_FLAG, nullptr, &bytes,
                                 &size))
            throw Error("localCertificateEncoding");
    }
    ~Encoded() {
        if (bytes)
            LocalFree(bytes);
    }
};
} // namespace
DevelopmentKey::~DevelopmentKey() {
    if (handle && NCryptDeleteKey(handle, NCRYPT_SILENT_FLAG) != ERROR_SUCCESS)
        NCryptFreeObject(handle);
}
// Schannel needs a named key during credential acquisition. Generate a
// unique, non-exportable key. Never register the certificate in a store.
PCCERT_CONTEXT DevelopmentKey::localhost_certificate(unsigned hours) {
    Key provider;
    auto container = L"Hapanta local " + wide(random_hex(24));
    if (NCryptOpenStorageProvider(&provider.handle, MS_KEY_STORAGE_PROVIDER, 0) ||
        NCryptCreatePersistedKey(provider.handle, &handle, NCRYPT_RSA_ALGORITHM, container.c_str(), 0, 0))
        throw Error("localCertificateKey");
    DWORD bits = 2048;
    if (NCryptSetProperty(handle, NCRYPT_LENGTH_PROPERTY, reinterpret_cast<PBYTE>(&bits), sizeof(bits), 0) ||
        NCryptFinalizeKey(handle, 0))
        throw Error("localCertificateKey");
    BYTE distinguished[256]{};
    CERT_NAME_BLOB name{sizeof(distinguished), distinguished};
    if (!CertStrToNameW(X509_ASN_ENCODING, L"CN=localhost", CERT_X500_NAME_STR, nullptr, name.pbData,
                        &name.cbData, nullptr))
        throw Error("localCertificateName");
    CERT_ALT_NAME_ENTRY alt{};
    alt.dwAltNameChoice = CERT_ALT_NAME_DNS_NAME;
    alt.pwszDNSName = const_cast<LPWSTR>(L"localhost");
    CERT_ALT_NAME_INFO dns{1, &alt};
    Encoded san(X509_ALTERNATE_NAME, &dns);
    LPSTR oid = const_cast<LPSTR>(szOID_PKIX_KP_SERVER_AUTH);
    CERT_ENHKEY_USAGE usage{1, &oid};
    Encoded eku(X509_ENHANCED_KEY_USAGE, &usage);
    CERT_EXTENSION fields[]{{const_cast<LPSTR>(szOID_SUBJECT_ALT_NAME2), FALSE, {san.size, san.bytes}},
                            {const_cast<LPSTR>(szOID_ENHANCED_KEY_USAGE), FALSE, {eku.size, eku.bytes}}};
    CERT_EXTENSIONS extensions{2, fields};
    CRYPT_ALGORITHM_IDENTIFIER signature{const_cast<LPSTR>(szOID_RSA_SHA256RSA), {}};
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER tick{};
    tick.LowPart = now.dwLowDateTime;
    tick.HighPart = now.dwHighDateTime;
    tick.QuadPart += hours * 60ull * 60 * 10000000;
    FILETIME until{tick.LowPart, tick.HighPart};
    SYSTEMTIME end{};
    if (!FileTimeToSystemTime(&until, &end))
        throw Error("localCertificateTime");
    CRYPT_KEY_PROV_INFO info{};
    info.pwszContainerName = container.data();
    info.pwszProvName = const_cast<LPWSTR>(MS_KEY_STORAGE_PROVIDER);
    info.dwKeySpec = 0; // NCryptOpenKey receives the same legacy spec as creation.
    auto cert =
        CertCreateSelfSignCertificate(handle, &name, 0, &info, &signature, nullptr, &end, &extensions);
    if (!cert)
        throw Error("localCertificateUnavailable");
    return cert;
}
} // namespace hap::rt::lib::net
