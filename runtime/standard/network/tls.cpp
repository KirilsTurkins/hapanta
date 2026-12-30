#define SECURITY_WIN32
#define SCHANNEL_USE_BLACKLISTS
#include "standard/network/network.hpp"
#include "standard/data/providers.hpp"
#include "standard/desktop/windows.hpp"
#include "standard/data/unicode.hpp"
#include "standard/network/development_tls.hpp"
#include <winternl.h>
#include <security.h>
#include <schannel.h>
#include <wincrypt.h>
#include <array>
#include <filesystem>
#include <fstream>
#pragma comment(lib, "secur32.lib")
#pragma comment(lib, "crypt32.lib")

namespace hap::rt::lib::net {
namespace {
struct Certificates {
    HCERTSTORE store{};
    PCCERT_CONTEXT cert{};
    HCERTCHAINENGINE engine{};
    std::string pinned;
    Certificates() = default;
    Certificates(const Certificates&) = delete;
    ~Certificates() {
        if (engine)
            CertFreeCertificateChainEngine(engine);
        if (cert)
            CertFreeCertificateContext(cert);
        if (store)
            CertCloseStore(store, 0);
    }
    void select(const std::string& thumbprint) {
        // The Windows thumbprint locates the operator's own certificate.
        // Its private key remains in the Windows key provider.
        require(thumbprint.size() == 40, "expected a certificate thumbprint from CurrentUser/My");
        BYTE bytes[20];
        for (size_t i = 0; i < sizeof(bytes); ++i) {
            auto a = hex_digit(thumbprint[i * 2]), b = hex_digit(thumbprint[i * 2 + 1]);
            require(a >= 0 && b >= 0, "invalid certificate thumbprint");
            bytes[i] = static_cast<BYTE>(a * 16 + b);
        }
        store = CertOpenStore(
            CERT_STORE_PROV_SYSTEM_W, 0, 0,
            CERT_SYSTEM_STORE_CURRENT_USER | CERT_STORE_OPEN_EXISTING_FLAG | CERT_STORE_READONLY_FLAG, L"MY");
        if (!store)
            throw Error("certificateUnavailable");
        CRYPT_HASH_BLOB id{sizeof(bytes), bytes};
        cert = CertFindCertificateInStore(store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, CERT_FIND_HASH,
                                          &id, nullptr);
        if (!cert || CertVerifyTimeValidity(nullptr, cert->pCertInfo) != 0)
            throw Error("certificateUnavailable");
    }
    void anchor(const std::string& file) {
        // An explicitly granted DER root creates an exclusive chain engine
        // for this port. Neither the system nor user trust store is changed.
        std::ifstream input(std::filesystem::path(wide(file)), std::ios::binary | std::ios::ate);
        auto n = static_cast<std::streamoff>(input.tellg());
        if (n <= 0 || n > (1 << 20))
            throw Error("invalidTrustRoot");
        std::vector<BYTE> bytes(static_cast<size_t>(n));
        if (!input.seekg(0).read(reinterpret_cast<char*>(bytes.data()), n))
            throw Error("invalidTrustRoot");
        install(bytes);
    }
    void install(std::span<const BYTE> bytes) {
        store = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_CREATE_NEW_FLAG, nullptr);
        if (!store ||
            !CertAddEncodedCertificateToStore(store, X509_ASN_ENCODING, bytes.data(),
                                              static_cast<DWORD>(bytes.size()), CERT_STORE_ADD_NEW, nullptr))
            throw Error("invalidTrustRoot");
        CERT_CHAIN_ENGINE_CONFIG config{};
        config.cbSize = sizeof(config);
        if (pinned.empty())
            config.hExclusiveRoot = store;
        else
            config.hExclusiveTrustedPeople = store;
        config.dwFlags = CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL;
        if (!CertCreateCertificateChainEngine(&config, &engine))
            throw Error("invalidTrustRoot");
    }
    void verify(CtxtHandle& session, std::wstring& dns) const {
        if (!engine)
            return; // Windows performs automatic system validation in this mode.
        PCCERT_CONTEXT remote{};
        if (QueryContextAttributesW(&session, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &remote) != SEC_E_OK ||
            !remote)
            throw Error("certificateRejected");
        verify_owned(remote, dns);
    }
    void verify_owned(PCCERT_CONTEXT remote, std::wstring& dns) const {
        struct Peer {
            PCCERT_CONTEXT cert{};
            PCCERT_CHAIN_CONTEXT chain{};
            ~Peer() {
                if (chain)
                    CertFreeCertificateChain(chain);
                if (cert)
                    CertFreeCertificateContext(cert);
            }
        } peer{remote};
        if (!peer.cert)
            throw Error("certificateRejected");
        auto encoded = reinterpret_cast<const char*>(peer.cert->pbCertEncoded);
        if (!pinned.empty() && (pinned != std::string_view(encoded, peer.cert->cbCertEncoded) ||
                                CertVerifyTimeValidity(nullptr, peer.cert->pCertInfo) != 0))
            throw Error("certificateRejected");
        CERT_CHAIN_PARA params{};
        params.cbSize = sizeof(params);
        auto usage = const_cast<char*>(szOID_PKIX_KP_SERVER_AUTH);
        params.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND;
        params.RequestedUsage.Usage = {1, &usage};
        DWORD flags = CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL | CERT_CHAIN_DISABLE_AIA;
        if (!pinned.empty())
            flags |= CERT_CHAIN_ENABLE_PEER_TRUST;
        if (!CertGetCertificateChain(engine, peer.cert, nullptr, peer.cert->hCertStore, &params, flags,
                                     nullptr, &peer.chain))
            throw Error("certificateRejected");
        SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl{};
        ssl.cbSize = sizeof(ssl);
        ssl.dwAuthType = AUTHTYPE_SERVER;
        ssl.pwszServerName = dns.data();
        CERT_CHAIN_POLICY_PARA policy{};
        policy.cbSize = sizeof(policy);
        policy.pvExtraPolicyPara = &ssl;
        CERT_CHAIN_POLICY_STATUS result{};
        result.cbSize = sizeof(result);
        if (!CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, peer.chain, &policy, &result) ||
            result.dwError)
            throw Error("certificateRejected");
    }
};
struct Schannel;
struct Session final : Channel {
    Link raw;
    std::shared_ptr<Schannel> credentials;
    CtxtHandle session{};
    SecPkgContext_StreamSizes sizes{};
    std::string cipher, plain, alpn;
    std::mutex input, output;
    bool closed = false, flushed = false;
    Session(Link link, std::shared_ptr<Schannel> owner)
        : raw(std::move(link)), credentials(std::move(owner)) {
        SecInvalidateHandle(&session);
    }
    ~Session() override {
        if (SecIsValidHandle(&session))
            DeleteSecurityContext(&session);
    }
    void handshake();
    SECURITY_STATUS exchange(bool initial, bool closing);
    bool connected() override {
        return !closed && (!plain.empty() || !cipher.empty() || raw->connected());
    }
    std::string read(size_t limit) override;
    void write(std::string_view data) override;
    void finish() override;
    void more() {
        if (cipher.size() >= (256u << 10))
            throw Error("tlsLimit");
        auto data = raw->read(16384);
        if (data.empty())
            throw Error("tlsTruncated");
        cipher += data;
    }
    void retain(const SecBuffer* data, size_t n) {
        for (size_t i = 0; i < n; ++i)
            if (data[i].BufferType == SECBUFFER_EXTRA) {
                if (data[i].cbBuffer > cipher.size())
                    throw Error("tlsFailed");
                cipher.erase(0, cipher.size() - data[i].cbBuffer);
                return;
            }
        cipher.clear();
    }
};
struct Schannel final : Credentials, std::enable_shared_from_this<Schannel> {
    bool server;
    bool syslog;
    std::wstring name;
    Certificates store;
    CredHandle handle{};
    Schannel(bool inbound, const std::string& dns, const std::string& config, bool project = false,
             bool logging = false)
        : server(inbound), syslog(logging), name(wide(dns)) {
        SecInvalidateHandle(&handle);
        DevelopmentKey development;
        SCH_CREDENTIALS credentials{};
        credentials.dwVersion = SCH_CREDENTIALS_VERSION;
        credentials.dwFlags = SCH_USE_STRONG_CRYPTO;
        TLS_PARAMETERS tls{};
        // RFC 9662 permits TLS 1.2 only on the dedicated Syslog profile.
        // No early application data is sent before negotiation and peer checks.
        tls.grbitDisabledProtocols = SP_PROT_SSL2 | SP_PROT_SSL3 | SP_PROT_TLS1_0 | SP_PROT_TLS1_1;
        if (!syslog)
            tls.grbitDisabledProtocols |= SP_PROT_TLS1_2;
        credentials.cTlsParameters = 1;
        credentials.pTlsParameters = &tls;
        if (server) {
            if (config == "development")
                store.cert = development.localhost_certificate();
            else
                store.select(config);
            credentials.cCreds = 1;
            credentials.paCred = &store.cert;
        } else {
            credentials.dwFlags |= SCH_CRED_NO_DEFAULT_CREDS;
            if (config.empty()) {
                credentials.dwFlags |=
                    SCH_CRED_AUTO_CRED_VALIDATION | SCH_CRED_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;
            } else {
                if (project) {
                    store.pinned = config;
                    store.install({reinterpret_cast<const BYTE*>(config.data()), config.size()});
                } else
                    store.anchor(config);
                credentials.dwFlags |= SCH_CRED_MANUAL_CRED_VALIDATION;
            }
        }
        TimeStamp expires{};
        auto direction = server ? SECPKG_CRED_INBOUND : SECPKG_CRED_OUTBOUND;
        auto status = AcquireCredentialsHandleW(nullptr, const_cast<wchar_t*>(UNISP_NAME_W), direction,
                                                nullptr, &credentials, nullptr, nullptr, &handle, &expires);
        if (status != SEC_E_OK)
            throw Error("tlsCredentials");
    }
    ~Schannel() override {
        if (SecIsValidHandle(&handle))
            FreeCredentialsHandle(&handle);
    }
    std::string certificate() const override {
        if (!store.cert || !server)
            throw Error("certificateUnavailable");
        return {reinterpret_cast<const char*>(store.cert->pbCertEncoded), store.cert->cbCertEncoded};
    }
    Link handshake(Link link, std::string_view alpn) override {
        auto tls = std::make_shared<Session>(std::move(link), shared_from_this());
        tls->alpn = alpn;
        tls->handshake();
        return tls;
    }
};
SECURITY_STATUS Session::exchange(bool initial, bool closing) {
    auto& owner = *credentials;
    SecBuffer incoming[2]{{static_cast<unsigned long>(cipher.size()), SECBUFFER_TOKEN, cipher.data()},
                          {0, SECBUFFER_EMPTY, nullptr}};
    SecBufferDesc in{SECBUFFER_VERSION, 2, incoming};
    struct Token {
        SecBuffer value{0, SECBUFFER_TOKEN, nullptr};
        ~Token() {
            if (value.pvBuffer)
                FreeContextBuffer(value.pvBuffer);
        }
    } token;
    SecBufferDesc out{SECBUFFER_VERSION, 1, &token.value};
    unsigned long flags{};
    TimeStamp expires{};
    SECURITY_STATUS status;
    auto previous = initial ? nullptr : &session;
    if (owner.server) {
        constexpr DWORD ask = ASC_REQ_SEQUENCE_DETECT | ASC_REQ_REPLAY_DETECT | ASC_REQ_CONFIDENTIALITY |
                              ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_STREAM;
        status = AcceptSecurityContext(&owner.handle, previous, closing ? nullptr : &in, ask,
                                       SECURITY_NATIVE_DREP, &session, &out, &flags, &expires);
    } else {
        DWORD ask = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT | ISC_REQ_CONFIDENTIALITY |
                    ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM;
        if (owner.store.engine)
            ask |= ISC_REQ_MANUAL_CRED_VALIDATION;
        auto* inputBuffers = initial || closing ? nullptr : &in;
        // The Schannel ALPN buffer consists of a counted list of protocol lists.
        struct Offer {
            ULONG size;
            SEC_APPLICATION_PROTOCOL_NEGOTIATION_EXT extension;
            USHORT length;
            unsigned char protocol[256];
        } offer{};
        SecBuffer buffer{};
        SecBufferDesc protocols{SECBUFFER_VERSION, 1, &buffer};
        if (initial && !alpn.empty()) {
            require(alpn.size() <= 255, "invalid ALPN identifier");
            offer.extension = SecApplicationProtocolNegotiationExt_ALPN;
            offer.length = static_cast<USHORT>(alpn.size() + 1);
            offer.size = sizeof(offer.extension) + sizeof(offer.length) + offer.length;
            offer.protocol[0] = static_cast<unsigned char>(alpn.size());
            std::memcpy(offer.protocol + 1, alpn.data(), alpn.size());
            buffer = {static_cast<ULONG>(sizeof(offer.size) + offer.size), SECBUFFER_APPLICATION_PROTOCOLS,
                      &offer};
            inputBuffers = &protocols;
        }
        status = InitializeSecurityContextW(&owner.handle, previous, owner.name.data(), ask, 0,
                                            SECURITY_NATIVE_DREP, inputBuffers, 0, &session, &out, &flags,
                                            &expires);
    }
    if (status == SEC_E_INCOMPLETE_MESSAGE)
        return status;
    if (status != SEC_E_OK && status != SEC_I_CONTINUE_NEEDED && status != SEC_I_CONTEXT_EXPIRED)
        throw Error(owner.server ? "tlsFailed" : "peerRejected");
    if (token.value.pvBuffer && token.value.cbBuffer)
        raw->write({static_cast<const char*>(token.value.pvBuffer), token.value.cbBuffer});
    if (!closing)
        retain(incoming, 2);
    return status;
}
void Session::handshake() {
    const bool opening = !SecIsValidHandle(&session);
    bool first = opening;
    size_t traffic = 0;
    for (size_t step = 0; step < 1024; ++step) {
        if ((credentials->server || !first) && cipher.empty())
            more();
        auto status = exchange(first, false);
        if (status == SEC_E_INCOMPLETE_MESSAGE) {
            more();
            continue;
        }
        first = false;
        if (status == SEC_I_CONTINUE_NEEDED) {
            if (++traffic > 32)
                throw Error("tlsLimit");
            continue;
        }
        if (status != SEC_E_OK)
            throw Error("tlsFailed");
        // Check the actual negotiation before releasing any application bytes.
        SecPkgContext_ConnectionInfo connection{};
        SecPkgContext_CipherInfo negotiated{};
        negotiated.dwVersion = SECPKGCONTEXT_CIPHERINFO_V1;
        if (QueryContextAttributesW(&session, SECPKG_ATTR_CONNECTION_INFO, &connection) != SEC_E_OK ||
            QueryContextAttributesW(&session, SECPKG_ATTR_CIPHER_INFO, &negotiated) != SEC_E_OK)
            throw Error("tlsPolicy");
        const auto suite = negotiated.dwCipherSuite;
        const bool server = credentials->server;
        const bool modern =
            connection.dwProtocol == DWORD(server ? SP_PROT_TLS1_3_SERVER : SP_PROT_TLS1_3_CLIENT) &&
            (suite == 0x1301 || suite == 0x1302 || suite == 0x1303);
        // ECDHE_RSA and ECDHE_ECDSA with AES-GCM only.
        const bool compatible = credentials->syslog &&
            connection.dwProtocol == DWORD(server ? SP_PROT_TLS1_2_SERVER : SP_PROT_TLS1_2_CLIENT) &&
            (suite == 0xc02f || suite == 0xc030 || suite == 0xc02b || suite == 0xc02c);
        if (!modern && !compatible)
            throw Error("tlsPolicy");
        if (!credentials->server)
            credentials->store.verify(session, credentials->name);
        // A protocol-specific client must not send its preface or any
        // application credentials on a connection without the requested ALPN.
        // TLS 1.3 session tickets can reenter handshake() from read().
        // They do not negotiate a new application protocol.
        if (opening && !alpn.empty()) {
            SecPkgContext_ApplicationProtocol protocol{};
            if (QueryContextAttributesW(&session, SECPKG_ATTR_APPLICATION_PROTOCOL, &protocol) != SEC_E_OK ||
                protocol.ProtoNegoStatus != SecApplicationProtocolNegotiationStatus_Success ||
                protocol.ProtoNegoExt != SecApplicationProtocolNegotiationExt_ALPN ||
                protocol.ProtocolIdSize != alpn.size() ||
                std::memcmp(protocol.ProtocolId, alpn.data(), alpn.size()) != 0)
                throw Error("tlsProtocol");
        }
        if (QueryContextAttributesW(&session, SECPKG_ATTR_STREAM_SIZES, &sizes) != SEC_E_OK ||
            !sizes.cbMaximumMessage || sizes.cbMaximumMessage > (1u << 20))
            throw Error("tlsFailed");
        return;
    }
    throw Error("tlsLimit");
}
std::string Session::read(size_t limit) {
    std::unique_lock lock(input, std::try_to_lock);
    require(lock.owns_lock() && limit, "a TLS session accepts one reader at a time");
    while (plain.empty() && !closed) {
        if (cipher.empty())
            more();
        SecBuffer buffers[4]{};
        buffers[0] = {static_cast<unsigned long>(cipher.size()), SECBUFFER_DATA, cipher.data()};
        SecBufferDesc view{SECBUFFER_VERSION, 4, buffers};
        auto status = DecryptMessage(&session, &view, 0, nullptr);
        if (status == SEC_E_INCOMPLETE_MESSAGE) {
            more();
            continue;
        }
        if (status == SEC_I_CONTEXT_EXPIRED) {
            closed = true;
            break;
        }
        if (status != SEC_E_OK && status != SEC_I_RENEGOTIATE)
            throw Error("tlsFailed");
        for (auto& part : buffers) {
            if (part.BufferType == SECBUFFER_DATA && part.cbBuffer)
                plain.append(static_cast<const char*>(part.pvBuffer), part.cbBuffer);
        }
        retain(buffers, 4);
        if (status == SEC_I_RENEGOTIATE) {
            std::lock_guard writer(output);
            handshake();
        }
    }
    auto data = plain.substr(0, limit);
    plain.erase(0, data.size());
    return data;
}
void Session::write(std::string_view data) {
    std::unique_lock lock(output, std::try_to_lock);
    require(lock.owns_lock() && !flushed, "a TLS session accepts one writer at a time");
    size_t written = 0;
    while (!data.empty()) {
        auto n = static_cast<unsigned long>(std::min<size_t>(sizes.cbMaximumMessage, data.size()));
        std::string frame(size_t(sizes.cbHeader) + n + sizes.cbTrailer, '\0');
        auto body = frame.data() + sizes.cbHeader;
        std::memcpy(body, data.data(), n);
        SecBuffer buffers[4]{{sizes.cbHeader, SECBUFFER_STREAM_HEADER, frame.data()},
                             {n, SECBUFFER_DATA, body},
                             {sizes.cbTrailer, SECBUFFER_STREAM_TRAILER, body + n},
                             {0, SECBUFFER_EMPTY, nullptr}};
        SecBufferDesc view{SECBUFFER_VERSION, 4, buffers};
        if (EncryptMessage(&session, 0, &view, 0) != SEC_E_OK)
            throw Error("tlsFailed", written);
        std::string encrypted;
        encrypted.reserve(frame.size());
        for (auto& part : buffers)
            if (part.cbBuffer)
                encrypted.append(static_cast<const char*>(part.pvBuffer), part.cbBuffer);
        try {
            raw->write(encrypted);
        } catch (const Error&) {
            throw Error("writeFailed", written);
        }
        data.remove_prefix(n);
        written += n;
    }
}
void Session::finish() {
    std::scoped_lock lock(input, output);
    if (flushed)
        return;
    flushed = true;
    DWORD shutdown = SCHANNEL_SHUTDOWN;
    SecBuffer token{sizeof(shutdown), SECBUFFER_TOKEN, &shutdown};
    SecBufferDesc message{SECBUFFER_VERSION, 1, &token};
    if (ApplyControlToken(&session, &message) != SEC_E_OK)
        throw Error("tlsFailed");
    exchange(false, true);
    raw->finish();
}
} // namespace
// One authenticated TLS exchange with two direction-specific exporters.
// No application data is sent until the protocol and peer have been verified.
V export_exchange(const Security& security, Link link, const V& options, size_t limit) {
    auto owner = std::dynamic_pointer_cast<Schannel>(security);
    require(owner && !owner->server, "expected client TLS credentials");
    const auto request = octets(field(options, "bytes"));
    if (request.size() > limit)
        throw Error("limit");
    Session channel(std::move(link), owner);
    channel.alpn = octets(field(options, "alpn"));
    require(!channel.alpn.empty(), "expected an ALPN identifier for a TLS exporter");
    channel.handshake();
    auto label = octets(field(options, "label"));
    auto derive = [&](const V& value) {
        auto data = octets(value);
        // Schannel counts the terminating NUL in cbLabel and removes it
        // before passing the label to the TLS exporter.
        require(!label.empty() && label.size() < USHRT_MAX && label.find('\0') == std::string::npos &&
                    data.size() <= USHRT_MAX,
                "invalid TLS exporter input");
        auto contextBytes = data.empty() ? nullptr : reinterpret_cast<PBYTE>(data.data());
        SecPkgContext_KeyingMaterialInfo info{static_cast<WORD>(label.size() + 1), label.data(),
                                             static_cast<WORD>(data.size()), contextBytes, 32};
        SecPkgContext_KeyingMaterial material{};
        if (SetContextAttributesW(&channel.session, SECPKG_ATTR_KEYING_MATERIAL_INFO, &info, sizeof(info)) !=
                SEC_E_OK ||
            QueryContextAttributesW(&channel.session, SECPKG_ATTR_KEYING_MATERIAL, &material) != SEC_E_OK ||
            !material.pbKeyingMaterial)
            throw Error("tlsExporter");
        struct Release {
            SecPkgContext_KeyingMaterial& key;
            ~Release() {
                SecureZeroMemory(key.pbKeyingMaterial, key.cbKeyingMaterial);
                FreeContextBuffer(key.pbKeyingMaterial);
            }
        } release{material};
        if (material.cbKeyingMaterial != info.cbKeyingMaterial)
            throw Error("tlsExporter");
        return bytes({reinterpret_cast<const char*>(material.pbKeyingMaterial), material.cbKeyingMaterial});
    };
    auto client = derive(field(options, "client"));
    auto server = derive(field(options, "server"));
    channel.write(request);
    std::string reply;
    for (;;) {
        auto chunk = channel.read(std::min<size_t>(8192, limit - reply.size() + 1));
        if (chunk.empty())
            break;
        if (chunk.size() > limit - reply.size())
            throw Error("limit");
        reply += chunk;
    }
    channel.finish();
    return tag("exchange", record({{"client", client}, {"server", server}, {"bytes", bytes(reply)}}));
}
PeerVerifier trusted_peer(const std::string& dns, const std::string& root) {
    auto anchors = std::make_shared<Certificates>();
    anchors->anchor(root);
    return [anchors, name = wide(dns)](const void* peer) {
        if (!peer)
            throw Error("certificateRejected");
        auto host = name;
        anchors->verify_owned(CertDuplicateCertificateContext(static_cast<PCCERT_CONTEXT>(peer)), host);
    };
}
Security client_tls(const std::string& dns, const std::string& trust) {
    require(!dns.empty(), "expected a TLS peer name");
    return std::make_shared<Schannel>(false, dns, trust);
}
Security project_tls(const std::string& certificate) {
    require(!certificate.empty(), "missing local project certificate");
    return std::make_shared<Schannel>(false, "localhost", certificate, true);
}
Security syslog_tls(bool listen, const std::string& dns, const std::string& config) {
    return std::make_shared<Schannel>(listen, dns, config, false, true);
}
Security server_tls(const std::string& thumbprint) {
    return std::make_shared<Schannel>(true, "", thumbprint);
}
} // namespace hap::rt::lib::net
