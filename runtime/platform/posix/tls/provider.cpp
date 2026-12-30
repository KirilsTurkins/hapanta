#include "platform/posix/tls/session.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::net {
namespace {
struct Profile final : Credentials {
    std::unique_ptr<tls::Identity> identity;
    std::unique_ptr<tls::Trust> trust;
    explicit Profile(const std::string& config) : identity(std::make_unique<tls::Identity>(config)) {}
    Profile(const std::string& dns, const std::string& config, bool project = false)
        : trust(std::make_unique<tls::Trust>(dns, config, project)) {}
    Link handshake(Link raw, std::string_view alpn) override {
        auto channel = std::make_shared<tls::Session>(std::move(raw));
        channel->establish(identity.get(), trust.get(), alpn);
        return channel;
    }
    std::string certificate() const override {
        if (!identity)
            throw Error("certificateUnavailable");
        return identity->chain.front();
    }
};
} // namespace

Security client_tls(const std::string& dns, const std::string& trust) {
    require(!dns.empty(), "expected a TLS peer name");
    return std::make_shared<Profile>(dns, trust);
}
Security project_tls(const std::string& certificate) {
    require(!certificate.empty(), "missing local project certificate");
    return std::make_shared<Profile>("localhost", certificate, true);
}
Security server_tls(const std::string& config) {
    return std::make_shared<Profile>(config);
}
Security syslog_tls(bool listen, const std::string& dns, const std::string& config) {
    return listen ? server_tls(config) : client_tls(dns, config);
}

V export_exchange(const Security& security, Link link, const V& options, size_t limit) {
    auto owner = std::dynamic_pointer_cast<Profile>(security);
    require(owner && owner->trust, "expected client TLS credentials");
    auto request = octets(field(options, "bytes"));
    if (request.size() > limit)
        throw Error("limit");
    auto alpn = octets(field(options, "alpn")), label = octets(field(options, "label"));
    require(!alpn.empty() && alpn.size() <= 255, "invalid ALPN identifier for a TLS exporter");
    require(!label.empty() && label.size() <= 249 && label.find('\0') == label.npos,
            "invalid TLS exporter label");
    tls::Session channel(std::move(link));
    auto exporter = channel.establish(nullptr, owner->trust.get(), alpn);
    auto derive = [&](const V& value) {
        auto context = octets(value);
        require(context.size() <= 65535, "invalid TLS exporter context");
        auto key = tls::exported_key(exporter, label, context);
        return bytes(tls::view(key.data));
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
} // namespace hap::rt::lib::net
