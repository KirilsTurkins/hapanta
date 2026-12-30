#pragma once
#include "platform/posix/tls/wire.hpp"

namespace hap::rt::lib::net::tls {
// RFC 8446 sections 7.1 and 7.5. Both negotiated suites use SHA-256.
// Every requested output fits a single HKDF-Expand block (RFC 5869).
inline Key hmac(Input key, Input data) {
    Key result;
    digest_impl::mac<digest_impl::Sha2<256>>(key, data, result.data.data());
    return result;
}

inline Key expand(const Key& secret, View label, Input context = {}, size_t size = 32) {
    check(size > 0 && size <= 32 && !label.empty() && label.size() <= 249 && context.size() <= 255,
          "tlsExporter");
    auto info =
        u16(size) + vector_of(std::string("tls13 ").append(label), 1) + vector_of(view(context), 1) + byte(1);
    return hmac(secret.data, raw(info));
}
inline Key derived(const Key& secret) {
    return expand(secret, "derived", hash(""));
}
inline Key finished(const Key& secret, const Hash& transcript) {
    return hmac(expand(secret, "finished").data, snapshot(transcript));
}
inline Key exported_key(const Key& exporter, View label, View context) {
    return expand(expand(exporter, label, hash("")), "exporter", hash(context));
}

struct Schedule {
    Key master, client, server;
    void handshake(const Key& shared, const Hash& transcript) {
        const Key zero;
        auto early = hmac(zero.data, zero.data);
        auto hs = hmac(derived(early).data, shared.data);
        auto state = snapshot(transcript);
        client = expand(hs, "c hs traffic", state);
        server = expand(hs, "s hs traffic", state);
        master = hmac(derived(hs).data, zero.data);
    }
    // Called at the exact end of server Finished. The client Finished
    // must still use its handshake secret before installing its app key.
    Key application(const Hash& transcript) {
        auto state = snapshot(transcript);
        client = expand(master, "c ap traffic", state);
        server = expand(master, "s ap traffic", state);
        auto exporter = expand(master, "exp master", state);
        master = Key{};
        return exporter;
    }
};
} // namespace hap::rt::lib::net::tls
