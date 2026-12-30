#include "standard/web/http.hpp"
#include "common/development.hpp"
#include "standard/security/grant.hpp"
#include "standard/data/unicode.hpp"

#include <charconv>
#include <utility>

namespace hap::rt::lib::http {
namespace {
using namespace std::chrono;
struct Phase {
    std::string name;
    bool possible;
};
std::string chunk_size(size_t n) {
    char hex[2 * sizeof(n)];
    auto end = std::to_chars(hex, hex + sizeof(hex), n, 16);
    return std::string(hex, end.ptr) + "\r\n";
}
struct Remote final : Transport {
    net::Endpoint host;
    std::string authority, instance;
    net::Security tls;
    milliseconds timeout{};
    explicit Remote(std::string config) {
        if (config.starts_with("project:")) {
            auto peer = development::read(development::file_path(config.substr(8)));
            instance = peer.instance;
            authority = peer.authority;
            host = net::endpoint(authority, 443);
            host.host = "127.0.0.1"; // The project listener binds this address. TLS verifies localhost.
            tls = net::project_tls(peer.certificate);
            timeout = 15s;
            limit = body_limit;
            return;
        }
        auto opts = net::settings(config);
        for (auto& pair : opts)
            require(pair.first == "ms" || pair.first == "bytes" || pair.first == "trust",
                    "unsupported client option");
        Uri origin;
        require(!parse_uri(config, origin) && origin.has_authority && !origin.has_query &&
                    !origin.has_fragment && (origin.path.empty() || origin.path == "/") &&
                    (origin.scheme == "https" || origin.scheme == "http"),
                "client grant requires a fixed HTTP(S) origin");
        authority = origin.authority;
        host = net::endpoint(authority, origin.scheme == "https" ? 443 : 80);
        if (origin.scheme == "https") {
            tls = net::client_tls(host.host, opts["trust"]);
        } else
            require(host.local() && !opts.contains("trust"), "plain HTTP is restricted to loopback");
        limit = net::bound(opts, "bytes", body_limit, 1, 128u << 20);
        timeout = milliseconds(net::bound(opts, "ms", 15000, 1, 300000));
    }
    Input send(Message message, Site site) override {
        if (!instance.empty()) {
            expect(!message.path.starts_with("/_hapanta/") && !message.headers.contains("origin"), 403);
            Message challenge;
            challenge.method = "GET";
            challenge.path = "/_hapanta/peer";
            challenge.headers.add("x-hapanta-local-request", message.method + " " + message.path);
            auto proof = transmit_one(std::move(challenge), site);
            if (proof->status != 204)
                throw Phase{"approval", false};
            auto code = proof->head.headers.one("x-hapanta-local-code");
            try {
                development::approve(instance, code);
            } catch (const std::invalid_argument&) {
                throw Phase{"approval", false};
            }
            message.headers.add("x-hapanta-local-approval", code);
        }
        return transmit_one(std::move(message), site);
    }
    Input transmit_one(Message message, Site site) {
        auto& headers = message.headers;
        headers.add("host", authority);
        headers.add("connection", "close");
        if (message.streamed())
            headers.add("transfer-encoding", "chunked");
        else if (!message.body.empty() || !safe_method(message.method))
            headers.add("content-length", std::to_string(message.body.size()));
        auto prefix = message.method + " " + message.path + " HTTP/1.1\r\n" + headers.wire();
        expect(prefix.size() <= header_limit, 431);
        auto link = net::connect(host);
        if (tls)
            link = tls->handshake(std::move(link));
        Phase phase{"send", !safe_method(message.method)};
        try {
            link->write(prefix);
            if (message.streamed()) {
                size_t sent = 0;
                for (;;) {
                    Scope frame;
                    auto event = pull(message.source, site);
                    if (has(event, "end"))
                        break;
                    if (!has(event, "item"))
                        throw Phase{"source", phase.possible};
                    auto chunk = octets(field(event, "item"));
                    if (chunk.empty() || chunk.size() > limit - sent)
                        throw Phase{"source", phase.possible};
                    link->write(chunk_size(chunk.size()) + chunk + "\r\n");
                    sent += chunk.size();
                }
                link->write("0\r\n\r\n");
            } else if (!message.body.empty())
                link->write(message.body);
            phase.name = "response";
            return receive(link, false, limit, message.method == "HEAD", message.accept_gzip);
        } catch (const net::Error&) {
            throw phase;
        } catch (const Reject&) {
            throw phase;
        } catch (const Cancelled&) {
            throw phase;
        }
    }
};
V failed(const Phase& phase) {
    return tag(phase.possible ? "indeterminate" : "unavailable",
               record({{"phase", text(phase.name)}, {"possiblyApplied", flag(phase.possible)}}));
}
V transmit(const std::shared_ptr<Transport>& port, const V& description, bool compact, Site site) {
    if (port->life)
        port->life->check();
    Enter local(context);
    if (auto* peer = dynamic_cast<Remote*>(port.get()))
        context.deadline = std::min(context.deadline, Monotonic::now() + peer->timeout);
    bool write = false;
    bool started = false;
    try {
        if (!compact && has(description, "requireTls") && truth(field(description, "requireTls"))) {
            auto remote = std::dynamic_pointer_cast<Remote>(port);
            if (!remote || !remote->tls)
                return outcome("denied");
        }
        // Bind credential-bearing exchanges to the exact HTTPS authority
        // selected by the protocol, even on a different granted channel.
        if (!compact && has(description, "requireAuthority")) {
            auto remote = std::dynamic_pointer_cast<Remote>(port);
            if (!remote || !remote->tls || !remote->instance.empty() ||
                remote->authority != string(field(description, "requireAuthority")))
                return outcome("denied");
        }
        bool encoded_keys =
            !compact && has(description, "encodedKeys") && truth(field(description, "encodedKeys"));
        if (encoded_keys) {
            auto remote = std::dynamic_pointer_cast<Remote>(port);
            if (!remote || !remote->tls || !remote->instance.empty())
                return outcome("denied");
        }
        // Explicit wire coding is confined to a fixed remote exchange.
        // The Hapanta consumer controls decompression and its output limit.
        bool gzip = !compact && has(description, "allowGzip") && truth(field(description, "allowGzip"));
        if (gzip) {
            auto remote = std::dynamic_pointer_cast<Remote>(port);
            if (!remote || !remote->instance.empty())
                return outcome("denied");
        }
        auto message =
            request(compact ? description : field(description, "message"), port->limit, encoded_keys, gzip);
        // Authorization stays reserved in user headers. A single credential
        // may only travel over the checked, non-project HTTPS channel.
        if (!compact && has(description, "authorization")) {
            if (!has(description, "requireAuthority"))
                return outcome("denied");
            auto credential = string(field(description, "authorization"));
            if (credential.starts_with("DPoP ")) {
                if (message.headers.one("dpop").empty())
                    return outcome("denied");
            } else if (!credential.starts_with("Basic ") && !credential.starts_with("Bearer ") &&
                       !credential.starts_with("AWS4-HMAC-SHA256 ")) {
                return outcome("denied");
            }
            message.headers.add("authorization", std::move(credential));
        }
        write = !safe_method(message.method);
        if (compact) {
            expect(!message.streamed() && message.headers.pairs.empty());
            if (!message.body.empty())
                message.headers.add("content-type", "application/json");
        }
        auto input = port->send(std::move(message), site);
        started = true;
        input->constrain(port->limit);
        auto status = integer(input->status);
        if (compact)
            return tag("received", record({{"status", status}, {"body", bytes(input->collect())}}));
        Borrow scope;
        auto ended = std::make_shared<std::atomic<bool>>(false);
        auto weak = std::weak_ptr(input);
        auto stream = source(scope, [weak, ended](Site) -> SourceEvent {
            auto reader = weak.lock();
            require(reader != nullptr, "exchange has ended");
            try {
                auto data = reader->next();
                if (data.empty()) {
                    *ended = true;
                    return outcome("end");
                }
                return data;
            } catch (const Reject&) {
                return read_error(0, "malformed");
            } catch (const net::Error& e) {
                return read_error(0, e.kind);
            }
        });
        auto trailers = scope.verb([weak, ended](P, P, Site) {
            auto reader = weak.lock();
            require(reader != nullptr, "exchange has ended");
            return *ended ? tag("trailers", reader->trailers.as_value()) : outcome("pending");
        });
        auto head = record({{"status", status}, {"headers", input->head.headers.as_value()}});
        return run(field(description, "run"),
                   record({{"head", head}, {"body", stream}, {"trailers", trailers}}), site);
    } catch (const Phase& failure) {
        if (!compact)
            return failed(failure);
    } catch (const net::Error& e) {
        started = started || e.accepted != 0;
        if (!compact)
            return failed({started ? "response" : "connect", started && write});
    } catch (const Reject&) {
        if (!compact)
            return failed({started ? "response" : "request", started && write});
    } catch (const Cancelled&) {
        if (context.stop.stop_requested())
            throw;
        if (!compact)
            return failed({"deadline", started && write});
    }
    return outcome("unavailable");
}
} // namespace
V client(std::shared_ptr<Transport> port, bool exchange_enabled) {
    Fields fields;
    fields.emplace("send", callable(
                               [port](P, P input, Site site) {
                                   require(input != nullptr, "missing request");
                                   return transmit(port, *input, true, site);
                               },
                               true));
    if (exchange_enabled) {
        fields.emplace("exchange", callable(
                                       [port](P, P input, Site site) {
                                           require(input != nullptr, "missing exchange");
                                           return transmit(port, *input, false, site);
                                       },
                                       true));
    }
    return record(std::move(fields));
}
V exchange(const V& port, const V& message, const V& callback, Site site) {
    return run(field(port, "exchange"), record({{"message", message}, {"run", callback}}), site);
}
} // namespace hap::rt::lib::http
namespace hap::rt::lib {
HAP_GRANT(client) {
    return http::client(std::make_shared<http::Remote>(value), false);
}
HAP_GRANT(exchange) {
    return http::client(std::make_shared<http::Remote>(value), true);
}
} // namespace hap::rt::lib
