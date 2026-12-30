#include "standard/web/gateway.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::http {
Response response(const V& reply) {
    auto data = option(reply, "reply", reply);
    auto code = index(field(data, "status"));
    expect(code >= 200 && code <= 599, 500);
    Response result;
    result.status = static_cast<int>(code);
    auto type = string(field(data, "media"));
    result.body = octets(field(data, "body"));
    if (type.empty())
        expect(result.body.empty(), 500);
    else {
        expect(code != 204 && code != 205 && code != 304, 500);
        validate_media(type);
        result.headers.add("content-type", type);
    }
    if (has(data, "location")) {
        auto path = string(field(data, "location"));
        expect(code == 303 && result.body.empty() && safe_value(path), 500);
        (void)target(path);
        result.headers.add("location", path);
    } else
        expect(code != 303, 500);
    if (has(reply, "headers"))
        append_user(result.headers, field(reply, "headers"), true);
    if (!result.headers.contains("cache-control"))
        result.headers.add("cache-control", "no-store");
    return result;
}
namespace {
std::string allowed(const Routes::Matches& methods, const std::vector<Endpoint>& routes) {
    std::string out;
    for (auto& pair : methods) {
        if (!out.empty())
            out += ", ";
        out += pair.first;
        auto& endpoint = routes[pair.second];
        if (pair.first == "GET" && endpoint.kind != "events" && endpoint.kind != "socket")
            out += ", HEAD";
    }
    return out;
}
Response preflight(const Message& request, const Routes::Matches& methods,
                   const std::vector<Endpoint>& routes) {
    auto method = request.headers.one("access-control-request-method");
    expect(methods.contains(method), 405);
    auto& endpoint = routes[methods.at(method)];
    expect(endpoint.kind == "api" || endpoint.kind == "static", 403);
    auto result = error(204);
    result.headers.add("access-control-allow-methods", allowed(methods, routes));
    auto headers = lower_ascii(request.headers.one("access-control-request-headers"));
    if (!headers.empty()) {
        auto remaining = std::string_view(headers);
        while (!remaining.empty()) {
            auto end = remaining.find(',');
            auto name = remaining.substr(0, end);
            while (name.starts_with(' '))
                name.remove_prefix(1);
            while (name.ends_with(' '))
                name.remove_suffix(1);
            expect(token(name) && (name == "content-type" || has(endpoint.op.headers, name)),
                   403);
            if (end == remaining.npos)
                break;
            remaining.remove_prefix(end + 1);
            expect(!remaining.empty());
        }
        result.headers.add("access-control-allow-headers", headers);
    }
    return result;
}
Response denied(int status) {
    auto response = error(status);
    if (status == 401)
        response.headers.add("www-authenticate", "Session realm=\"Hapanta\"");
    return response;
}
Response asset(const Endpoint& endpoint, const Headers& headers) {
    auto key = headers.one("if-none-match");
    auto etag = endpoint.asset.headers.one("etag");
    if (key == "*" || key == etag || key == "W/" + etag) {
        Response result;
        result.status = 304;
        result.headers = endpoint.asset.headers;
        return result;
    }
    return endpoint.asset;
}
} // namespace
void Gateway::admit(const Delivery& delivery) {
    auto& user = delivery.user;
    auto key = user->signed_in
                   ? "u:" + std::to_string(user->tenant.size()) + ":" + user->tenant + user->subject
                   : "a:" + delivery.peer;
    std::lock_guard lock(guard);
    auto now = Monotonic::now();
    if (quotas.size() >= 16384 && !quotas.contains(key)) {
        std::erase_if(quotas, [&](auto& p) { return p.second.first <= now; });
        expect(quotas.size() < 16384, 429);
    }
    auto& entry = quotas[key];
    if (entry.first <= now)
        entry = {now + limits.interval, 0};
    expect(entry.second < limits.rate, 429);
    ++entry.second;
}
Response Gateway::dispatch(Delivery& delivery, Site site) {
    Borrow scope;
    auto& headers = delivery.request.headers;
    auto origin = headers.one("origin");
    auto foreign = !origin.empty() && origin != delivery.origin;
    if (foreign)
        expect(origins.contains(origin) && !headers.contains("cookie"), 403);
    auto actor = auth::authorize(identity, delivery, scope);
    admit(delivery);
    auto internal = auth::account(delivery, actor, site);
    auto response = internal ? std::move(*internal) : handle(delivery, actor, site);
    if (!response.started) {
        actor->finish(response);
        if (!origins.empty())
            response.headers.add("vary", "Origin");
        if (foreign)
            response.headers.add("access-control-allow-origin", origin);
    }
    return response;
}
Response Gateway::handle(Delivery& delivery, const std::shared_ptr<auth::Binding>& actor, Site site) {
    auto& request = delivery.request;
    auto uri = target(request.path);
    auto pieces = segments(uri.path);
    auto matches = tree.find(pieces);
    if (matches.empty())
        return error(404);
    if (request.method == "OPTIONS" && request.headers.contains("origin"))
        return preflight(request, matches, routes);
    auto selected = matches.find(request.method == "HEAD" ? "GET" : request.method);
    if (selected == matches.end() ||
        (request.method == "HEAD" &&
         (routes[selected->second].kind == "events" || routes[selected->second].kind == "socket"))) {
        auto result = error(405);
        result.headers.add("allow", allowed(matches, routes));
        return result;
    }
    auto& handler = routes[selected->second];
    auto& op = handler.op;
    delivery.route = op.pattern;
    delivery.problems = &handler.failures;
    delivery.trace("match", text(op.pattern));
    auto path = op.bind_path(contracts, pieces, site);
    if (!op.policy.allows(*actor->principal, path)) {
        delivery.trace("denied");
        return denied(actor->principal->signed_in ? 403 : 401);
    }
    delivery.trace("authorized");
    auto& headers = request.headers;
    auto origin = headers.one("origin");
    if (handler.kind == "socket" || handler.kind == "submit")
        expect(origin == delivery.origin, 403);
    if (!safe_method(request.method) && handler.kind != "submit" && !actor->id.empty())
        expect(origin == delivery.origin && actor->verify(uri.path, headers.one("x-hapanta-csrf")), 403);
    if (handler.kind != "socket")
        expect(!headers.contains("upgrade") && !headers.contains("sec-websocket-key"));
    auto query = bind_fields(contracts, op.query, parameters(uri.query), site);
    auto fields = bind_fields(contracts, op.headers, headers.pairs, site, Source::headers);
    if (handler.kind == "socket" || handler.kind == "events") {
        expect(!headers.contains("transfer-encoding") &&
               (!headers.contains("content-length") || headers.one("content-length") == "0"));
        return live(handler, delivery, actor, limits, duplex, site);
    }
    delivery.read(limits.bytes, site);
    if (handler.kind == "static") {
        expect(request.body.empty());
        return asset(handler, headers);
    }
    V body;
    if (handler.kind == "submit") {
        expect(lower_ascii(headers.one("content-type")) == "application/x-www-form-urlencoded", 415);
        auto entries = parameters(request.body, true);
        std::optional<std::string> csrf;
        std::erase_if(entries, [&](auto& pair) {
            if (pair.first != "_csrf")
                return false;
            expect(!csrf, 403);
            csrf = pair.second;
            return true;
        });
        expect(csrf && actor->verify(uri.path, *csrf), 403);
        body = bind_fields(contracts, handler.form, std::move(entries), site, Source::submission);
    } else if (has(op.body, "none")) {
        expect(request.body.empty());
        body = unit();
    } else {
        expect(request.body.size() <= limits.bytes, 413);
        auto input = record({{"content", op.body}, {"bytes", bytes(request.body)},
                             {"media", text(headers.one("content-type"))}});
        auto decoded = apply(field(contracts, "request"), input, site);
        if (has(decoded, "invalid"))
            throw Reject(static_cast<int>(index(field(decoded, "invalid"))));
        body = field(decoded, "decoded");
    }
    Fields args{{"path", path}, {"headers", fields}, {"query", query},
                {"body", body}, {"context", resource(actor)}};
    // Wire names with hyphens cannot be bound as record fields. Preserve
    // repeated representation fields without exposing credentials or cookies.
    if (handler.kind == "api" && has(handler.options, "representation") &&
        boolean(field(handler.options, "representation"))) {
        Headers representation;
        for (auto& [key, value] : headers.pairs)
            if (key == "accept" || key == "range" || key == "if-range" || key == "if-match" ||
                key == "if-none-match" || key == "if-modified-since" || key == "if-unmodified-since")
                representation.pairs.emplace_back(key, value);
        args.emplace("representation",
                     record({{"method", text(request.method)}, {"fields", representation.as_value()}}));
    }
    auto input = record(std::move(args));
    if (handler.kind == "page" || handler.kind == "submit")
        return page(handler, delivery, input, actor, site);
    delivery.trace("handler");
    auto answer = apply(handler.action, input, site);
    expect((answer.kind == Kind::request) == handler.effect, 500);
    auto data = await_reply(answer, site);
    try {
        auto result = response(data);
        if (op.full()) {
            expect(result.body.size() <= limits.bytes, 500);
            auto packet = record({{"cases", op.cases}, {"status", integer(result.status)},
                                  {"media", text(result.headers.one("content-type"))},
                                  {"bytes", field(option(data, "reply", data), "body")}});
            expect(boolean(apply(field(contracts, "valid"), packet, site)), 500);
        }
        delivery.problems = nullptr;
        return result;
    } catch (const Reject&) {
        throw Reject(500);
    }
}
} // namespace hap::rt::lib::http
