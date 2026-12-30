#include "platform/posix/tls/handshake.hpp"
#include "standard/network/address.hpp"
#include <set>

namespace hap::rt::lib::net::tls {
namespace {
using namespace std::string_view_literals;
// RFC 8446 section 4.1.3. A HelloRetryRequest uses this fixed random.
constexpr View retry_random = "\xcf\x21\xad\x74\xe5\x9a\x61\x11\xbe\x1d\x8c\x02\x1e\x65\xb8\x91"
                              "\xc2\xa2\x11\x16\x7a\xbb\x8c\x5e\x07\x9e\x09\xe2\xc8\xa8\x33\x9c"sv;
template <class F> void extensions(View bytes, F inspect) {
    std::set<unsigned> seen;
    Cursor list{bytes};
    while (!list.empty()) {
        auto code = list.read();
        auto data = list.vector();
        check(seen.size() < 256 && seen.insert(code).second);
        inspect(code, data, list.empty());
    }
}
bool needs_name(View host) {
    return !ip::ipv4(host) && !ip::ipv6(host);
}
std::string alpn(View value) {
    return extension(16, vector_of(vector_of(value, 1)));
}
void offered_protocol(View encoded, View desired) {
    Cursor list{vector_body(encoded)};
    bool found = desired.empty();
    check(!list.empty());
    while (!list.empty()) {
        auto name = list.vector(1);
        check(!name.empty());
        if (name == desired)
            found = true;
    }
    check(found);
}
} // namespace

std::string client_hello(View host, View session, View point, View protocol, const Parameters* quic) {
    std::string exts;
    if (needs_name(host)) {
        auto dns = lower(host);
        check(!host.empty() && host.size() <= 253 &&
              dns.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-.") == View::npos);
        exts += extension(0, vector_of(byte(0) + vector_of(dns)));
    }
    exts += extension(43, vector_of(u16(0x0304), 1));
    exts += extension(10, vector_of(u16(p256)));
    exts += extension(51, vector_of(u16(p256) + vector_of(point)));
    exts += extension(13, vector_of(u16(0x0403) + u16(0x0503) + u16(0x0603) + u16(0x0804) + u16(0x0805) +
                                    u16(0x0806) + u16(0x0401) + u16(0x0501) + u16(0x0601)));
    if (!protocol.empty())
        exts += alpn(protocol);
    if (quic)
        exts += extension(57, quic->local);
    return message(1, u16(0x0303) + random_string(32) + vector_of(session, 1) +
                          vector_of(u16(aes128) + u16(chacha)) + vector_of(byte(0), 1) + vector_of(exts));
}

ClientOffer parse_client(View hello, View protocol, bool retry) {
    Cursor body{hello};
    check(body.read() == 0x0303);
    body.take(32);
    ClientOffer out;
    out.session = body.vector(1);
    check(out.session.size() <= 32);
    Cursor suites{body.vector()};
    while (!suites.empty()) {
        auto suite = suites.read();
        if (!out.suite && (suite == aes128 || suite == chacha))
            out.suite = suite;
    }
    check(out.suite && body.vector(1) == "\0"sv);
    out.stable = hello.substr(0, hello.size() - body.data.size());
    bool version = false, group = false, signature = false, shares = false, negotiable = protocol.empty();
    View groups;
    std::vector<unsigned> offered_shares;
    extensions(body.vector(), [&](unsigned type, View data, bool last) {
        // Only padding, key shares and PSK binders may vary after our
        // group retry. We never accept a PSK or any early application data.
        if (type != 21 && type != 51 && type != 41)
            out.stable += extension(type, data);
        switch (type) {
        case 0: {
            Cursor names{vector_body(data)};
            check(names.get() == 0);
            auto host = names.vector();
            check(!host.empty() && host.size() <= 253 && host.find('\0') == host.npos);
            names.end();
            out.sni = true;
            break;
        }
        case 10:
            groups = vector_body(data);
            group = offered(groups, p256);
            break;
        case 13:
            signature = offered(vector_body(data), 0x0403);
            break;
        case 16:
            offered_protocol(data, protocol);
            negotiable = true;
            break;
        case 21:
            check(data.find_first_not_of('\0') == View::npos);
            break;
        case 41:
            check(last);
            break;
        case 42:
        case 44: // no early data or server cookies in this profile
            throw Error("tlsProtocol");
        case 43:
            version = offered(vector_body(data, 1), 0x0304);
            break;
        case 51: {
            shares = true;
            Cursor list{vector_body(data)};
            std::set<unsigned> seen;
            while (!list.empty()) {
                auto group_id = list.read();
                auto point = list.vector();
                check(!point.empty() && seen.size() < 128 && seen.insert(group_id).second);
                offered_shares.push_back(group_id);
                if (group_id == p256) {
                    check(point.size() == 65 && point.front() == 4);
                    out.point = point;
                }
            }
            if (retry)
                check(seen.size() == 1 && !out.point.empty());
            break;
        }
        default:
            break;
        }
    });
    body.end();
    check(version && group && signature && shares && negotiable);
    Cursor supported{groups};
    for (auto id : offered_shares) {
        while (true) {
            check(!supported.empty());
            if (supported.read() == id)
                break;
        }
    }
    return out;
}

std::string server_hello(const ClientOffer& offer, View point) {
    auto random = point.empty() ? std::string(retry_random) : random_string(32);
    auto share = u16(p256);
    if (!point.empty())
        share += vector_of(point);
    auto exts = extension(43, u16(0x0304)) + extension(51, share);
    return message(2, u16(0x0303) + random + vector_of(offer.session, 1) + u16(offer.suite) + byte(0) +
                          vector_of(exts));
}

unsigned parse_server(View hello, View session, View& point) {
    Cursor body{hello};
    check(body.read() == 0x0303);
    // Our client offers only one group and its share on the first flight.
    // A group retry is invalid and cookie-only retries are unsupported.
    check(body.take(32) != retry_random && body.vector(1) == session);
    unsigned suite = body.read();
    check((suite == aes128 || suite == chacha) && body.get() == 0);
    bool version = false;
    extensions(body.vector(), [&](unsigned type, View data, bool) {
        if (type == 43)
            version = data == u16(0x0304);
        else if (type == 51) {
            Cursor share{data};
            check(share.read() == p256);
            point = share.vector();
            share.end();
        } else
            throw Error("tlsProtocol");
    });
    body.end();
    check(version && point.size() == 65 && point.front() == 4);
    return suite;
}

bool encrypted_extensions(View body, View protocol, bool sni, Parameters* quic) {
    bool negotiated = false, transport = false;
    extensions(vector_body(body), [&](unsigned type, View data, bool) {
        if (type == 0)
            check(sni && data.empty());
        else if (type == 10) {
            auto groups = vector_body(data);
            check(!groups.empty() && groups.size() % 2 == 0);
        } else if (type == 16) {
            check(!protocol.empty() && vector_body(vector_body(data), 1) == protocol);
            negotiated = true;
        } else if (type == 57 && quic) {
            quic->remote = data;
            transport = true;
        } else
            throw Error("tlsProtocol");
    });
    check(transport == (quic != nullptr));
    return negotiated == !protocol.empty();
}
std::string negotiated(View protocol, bool sni) {
    std::string exts;
    if (sni)
        exts += extension(0, "");
    if (!protocol.empty())
        exts += alpn(protocol);
    return message(8, vector_of(exts));
}
} // namespace hap::rt::lib::net::tls
