#include "platform/posix/tls/certificate.hpp"
#include "platform/posix/descriptor.hpp"
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <Security/Security.h>
#endif

namespace hap::rt::lib::net::tls {
using der::validate;
namespace {
bool read_file(const std::string& path, std::string& data, size_t limit, bool secret = false) {
    if (path.empty() || path.find('\0') != path.npos)
        return false;
    posix::Descriptor file(
        ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | (secret ? O_NOFOLLOW : 0)));
    struct stat status{};
    if (!file || ::fstat(file.fd, &status) || !S_ISREG(status.st_mode) || status.st_size <= 0 ||
        static_cast<uint64_t>(status.st_size) > limit)
        return false;
    if (secret && (status.st_uid != ::geteuid() || (status.st_mode & 077) != 0))
        return false;
    data.resize(size_t(status.st_size));
    for (size_t offset = 0; offset < data.size();) {
        auto n = ::read(file.fd, data.data() + offset, data.size() - offset);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        offset += size_t(n);
    }
    char extra;
    return ::read(file.fd, &extra, 1) == 0;
}

#ifdef __APPLE__
template <class T> struct Scoped {
    T value;
    explicit Scoped(T ref = nullptr) : value(ref) {}
    Scoped(const Scoped&) = delete;
    Scoped& operator=(const Scoped&) = delete;
    ~Scoped() {
        if (value)
            CFRelease(value);
    }
};

void apple_trust(const Chain& path, View host) {
    Scoped certificates(CFArrayCreateMutable(nullptr, 0, &kCFTypeArrayCallBacks));
    validate(certificates.value);
    for (const auto& item : path) {
        Scoped data(CFDataCreate(nullptr, raw(item).data(), CFIndex(item.size())));
        validate(data.value);
        Scoped cert(SecCertificateCreateWithData(nullptr, data.value));
        validate(cert.value);
        CFArrayAppendValue(certificates.value, cert.value);
    }
    Scoped dns(CFStringCreateWithBytes(nullptr, raw(host).data(), CFIndex(host.size()), kCFStringEncodingUTF8,
                                       false));
    validate(dns.value);
    Scoped policy(SecPolicyCreateSSL(true, dns.value));
    validate(policy.value);
    Scoped<SecTrustRef> trust;
    validate(SecTrustCreateWithCertificates(certificates.value, policy.value, &trust.value) ==
                 errSecSuccess &&
             trust.value);
    // A grant for this origin must not enable an issuer URL fetch.
    validate(SecTrustSetNetworkFetchAllowed(trust.value, false) == errSecSuccess);
    validate(SecTrustEvaluateWithError(trust.value, nullptr));
}
#else
Chain system_roots() {
    // Operating-system trust data only. Do not execute helpers or load a
    // crypto library, and never search the current directory or environment.
    for (const char* path :
         {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/ca-bundle.pem",
          "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem", "/etc/ssl/cert.pem"}) {
        std::string data;
        if (!read_file(path, data, 16u << 20))
            continue;
        // Distribution bundles may include comments outside PEM blocks.
        Chain roots;
        constexpr View start = "-----BEGIN CERTIFICATE-----", end = "-----END CERTIFICATE-----";
        View input = data;
        while (true) {
            auto begin = input.find(start);
            if (begin == View::npos)
                break;
            input.remove_prefix(begin);
            auto at = input.find(end);
            validate(at != View::npos && roots.size() < 4096);
            auto one = certificates_from_pem(input.substr(0, at + end.size()));
            roots.push_back(std::move(one.front()));
            input.remove_prefix(at + end.size());
        }
        if (!roots.empty())
            return roots;
    }
    throw Error("invalidTrustRoot");
}
#endif
} // namespace

void read_credentials(const std::string& path, std::string& data) {
    check(read_file(path, data, 4u << 20, true), "certificateUnavailable");
}

Trust::Trust(std::string dns, const std::string& grant, bool project)
    : host(std::move(dns)), pinned(project), system(!project && grant.empty()) {
    validate(!host.empty() && host.size() <= 253 && host.find('\0') == host.npos);
    if (pinned) {
        Certificate(grant).server(host);
        roots.push_back(grant);
    } else if (!system) {
        std::string data;
        check(read_file(grant, data, 1u << 20), "invalidTrustRoot");
        try {
            Certificate root{data};
            validate(root.ca && (!root.has_usage || (root.usage & 4)));
        } catch (const Error&) {
            throw Error("invalidTrustRoot");
        }
        roots.push_back(std::move(data));
    }
#ifndef __APPLE__
    else
        roots = system_roots();
#endif
}

PublicKey Trust::verify(const Chain& path) const {
    validate(!path.empty() && path.size() <= 16);
    Certificate leaf{path.front()};
    leaf.server(host);
    validate(!leaf.ca);
    if (pinned) {
        // CertificateVerify still has to prove possession of this key.
        validate(path.front() == roots.front());
        return leaf.key;
    }
#ifdef __APPLE__
    if (system) {
        apple_trust(path, host);
        return leaf.key;
    }
#endif
    // Only the explicit anchor or the OS-supplied roots can end a path.
    // The last certificate sent by an untrusted peer is not an anchor.
    auto last = leaf;
    for (size_t i = 1; i < path.size(); ++i) {
        for (size_t j = 0; j < i; ++j)
            validate(path[j] != path[i]);
        Certificate issuer{path[i]};
        validate(last.issued_by(issuer, i - 1));
        last = std::move(issuer);
    }
    for (const auto& encoded : roots) {
        if (last.der == encoded && path.size() > 1)
            return leaf.key;
        try {
            if (last.issued_by(Certificate(encoded), path.size() - 1))
                return leaf.key;
        } catch (const Error&) {
            // An unsupported anchor must never become trusted. Another
            // independent system anchor may still certify this issuer.
            if (!system)
                throw;
        }
    }
    throw Error("certificateRejected");
}
} // namespace hap::rt::lib::net::tls
