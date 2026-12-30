#include "standard/web/gateway.hpp"
#include "standard/data/codec.hpp"
#include "standard/data/providers.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::http {
Endpoint::Endpoint(const V& data, const V& verified)
    : op(verified, field(verified, "op")), kind(string(field(data, "kind"))) {
    auto handler = options = field(data, "handler");
    for (auto& envelope : items(field(verified, "failures"))) {
        int status = static_cast<int>(index(field(envelope, "status")));
        auto body = octets(field(envelope, "body"));
        configuration(status >= 400 && status <= 599 && body.size() <= 4096, "invalid gateway problem");
        failures.emplace(status, std::move(body));
    }
    if (kind == "static") {
        configuration(op.method == "GET", "static paths require GET");
        auto media = string(field(handler, "media"));
        asset.body = octets(field(handler, "body"));
        auto id = digest(asset.body);
        configuration(!has(handler, "digest") || string(field(handler, "digest")) == id,
                      "asset content does not match manifest");
        asset.headers.add("etag", "\"" + id + "\"");
        asset.headers.add("content-type", media);
        asset.headers.add("cache-control", op.policy.protected_route()
                                               ? "private, no-store"
                                               : "public, max-age=0, must-revalidate");
        return;
    }
    configuration(kind == "api" || kind == "page" || kind == "submit" || kind == "socket" || kind == "events",
                  "unknown endpoint kind");
    if (kind != "api")
        configuration(op.method == (kind == "submit" ? "POST" : "GET"), "wrong endpoint method");
    auto pure_key = kind == "page" ? "draw" : "respond";
    effect = has(handler, "run");
    configuration(effect != has(handler, pure_key), "expected one handler");
    configuration(effect || kind == "page" || kind == "api", "expected an effectful handler");
    action = field(handler, effect ? "run" : pure_key);
    configuration(action.kind == Kind::verb && !action.form && action.scalar(), "invalid handler");
    if (kind == "page" || kind == "submit")
        screen = option(verified, "screen");
    if (kind == "submit") {
        form = field(handler, "form");
        validation = field(handler, "validate");
        configuration(!validation.form && validation.kind == Kind::verb, "invalid validation rule");
    }
}
void Gateway::policies(const V& settings) {
    // The source planner has bound at most one policy per kind. Keep
    // endpoint parsing and local-origin enforcement with the transport.
    if (has(settings, "limit")) {
        const auto limit = field(settings, "limit");
        limits.bytes = count(field(limit, "bytes"));
        limits.active = count(field(limit, "inFlight"));
        limits.queue = count(field(limit, "queued"));
        limits.rate = count(field(limit, "requests"));
        limits.interval = interval(field(limit, "interval"));
    }
    if (has(settings, "timeout")) {
        const auto timeout = field(settings, "timeout");
        limits.read = interval(field(timeout, "read"));
        limits.handle = interval(field(timeout, "handle"));
        limits.write = interval(field(timeout, "write"));
        limits.drain = interval(field(timeout, "drain"));
    }
    if (!has(settings, "cors"))
        return;
    for (auto& origin : string_vector(field(settings, "cors"))) {
        Uri ref;
        configuration(!parse_uri(origin, ref) && ref.has_authority && !ref.has_query && !ref.has_fragment &&
                          ref.path.empty() && origin == lower_ascii(origin) &&
                          (ref.scheme == "https" || ref.scheme == "http"),
                      "invalid origin");
        auto peer = net::endpoint(ref.authority, ref.scheme == "https" ? 443 : 80);
        configuration((ref.scheme == "https" || peer.local()) && origins.insert(origin).second,
                      "invalid or repeated CORS origin");
    }
}
void Gateway::mount(const V& entry, Site site) {
    auto plan = apply(field(contracts, "plan"), entry, site);
    if (has(plan, "invalid"))
        throw std::invalid_argument(string(field(plan, "invalid")));
    auto index = routes.size();
    auto& handler = routes.emplace_back(entry, field(plan, "checked"));
    tree.insert(handler.op.path, handler.op.method, index);
    configuration(handler.asset.body.size() <= limits.bytes, "asset exceeds service limit");
    auto protected_route = handler.op.policy.protected_route();
    configuration(identity ||
                      (!protected_route && handler.kind != "submit" && handler.screen.kind == Kind::any),
                  "route requires an identity provider");
}
Gateway::Gateway(const V& plan, Site site, std::shared_ptr<auth::Authority> authority)
    : identity(std::move(authority)) {
    size_t i = 0;
    try {
        if (has(plan, "invalid"))
            throw Invalid{0, string(field(plan, "invalid"))};
        if (has(plan, "identity")) {
            auto incoming = lib::handle<auth::Authority>(field(plan, "identity"));
            configuration(!identity || identity == incoming, "incompatible identity provider");
            identity = incoming;
        }
        policies(field(plan, "settings"));
        contracts = field(plan, "contracts");
        std::set<std::string> operations;
        for (auto& entry : items(field(plan, "routes"))) {
            if (has(entry, "invalid"))
                throw Invalid{i, string(field(entry, "invalid"))};
            if (has(entry, "files")) {
                for (auto& asset : items(field(entry, "files")))
                    mount(asset, site);
            } else {
                mount(field(entry, "single"), site);
                auto& op = routes.back().op;
                configuration(!op.full() || operations.insert(op.name).second, "duplicate operation name");
            }
            ++i;
        }
    } catch (const std::invalid_argument& e) {
        throw Invalid{i, e.what()};
    } catch (const std::overflow_error&) {
        throw Invalid{i, "service value outside range"};
    } catch (const Reject&) {
        throw Invalid{i, "invalid route pattern"};
    }
}
namespace {
std::shared_ptr<Gateway> prepare(const std::shared_ptr<Host>& port, const V& plan, Site site) {
    configuration(port->gateway, "expected a gateway listener");
    auto app = std::make_shared<Gateway>(plan, site);
    app->duplex = field(plan, "duplex");
    if (app->identity && (!port->tls || app->identity->fixture))
        throw Invalid{0, "identity requires HTTPS"};
    if (app->identity && !app->identity->instance.empty()) {
        if (port->local.host != "localhost")
            throw Invalid{0, "project identity requires HTTPS on localhost"};
        app->project = app->identity->profile;
        app->instance = app->identity->instance;
    } else if (app->identity && port->development_certificate) {
        throw Invalid{0, "a development certificate cannot collect Windows passwords"};
    }
    return app;
}
void preflight(const V& port, const V& plan, Site site) {
    try {
        (void)prepare(handle<Host>(port), plan, site);
    } catch (const Invalid& e) {
        throw std::invalid_argument(e.reason);
    }
}
} // namespace
V simulate(const V& request, Site site) {
    auto spec = field(request, "config");
    Fixture scope(spec);
    auto authority = std::make_shared<auth::Authority>();
    authority->fixture = true;
    authority->life = scope.life;
    auto provided = auth::credentials(authority, scope, spec);
    auto plan = apply(field(request, "bind"), field(provided, "identity"), site);
    std::shared_ptr<Gateway> app;
    try {
        app = std::make_shared<Gateway>(plan, site, authority);
    } catch (const Invalid& e) {
        return e.value();
    }
    auto port = std::make_shared<Local>(app, scope);
    port->principal = auth::fixture_user(spec);
    port->disconnect = boolean(option(spec, "disconnect", flag(false)));
    auto client = truth(field(request, "browser")) ? browser_client(port, scope) : http::client(port, true);
    auto reply = run(field(spec, "run"), merge_fields(provided, client.get<Fields>()), site);
    scope.log->add("drain");
    return scope.observed(reply);
}
} // namespace hap::rt::lib::http
namespace hap::rt::lib {
HAP_RUNNER(listener,Gateway, http::preflight) {
    return http::configured([&] {
        auto host = handle<http::Host>(a);
        return http::serve(host, http::prepare(host, b, site), site);
    });
}
HAP_STD(fixture,Web) {
    return http::simulate(b, site);
}
} // namespace hap::rt::lib
