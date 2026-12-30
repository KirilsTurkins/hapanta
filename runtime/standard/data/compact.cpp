#include "standard/web/server.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::http {
namespace {
struct Compact final : Application {
    using Actions = std::map<std::string, V, std::less<>>;
    std::map<Strings, Actions> routes;
    V visitor;
    explicit Compact(const V& paths) {
        auto definitions = items(paths);
        if (definitions.empty() || definitions.size() > 4096)
            throw Invalid{0, "expected 1 to 4096 routes"};
        size_t i = 0;
        for (auto& route : definitions) {
            try {
                auto method = string(field(route, "method"));
                auto path = string(field(route, "target"));
                auto action = field(route, "handler");
                expect(string(field(route, "kind")) == "http" && action.kind == Kind::verb);
                expect(method == "GET" || method == "POST" || method == "PUT" || method == "DELETE");
                auto ref = target(path);
                expect(!ref.has_query);
                auto& ops = routes[segments(ref.path)];
                if (!ops.emplace(method, action).second)
                    throw Invalid{i, "duplicate literal route"};
            } catch (const Reject&) {
                throw Invalid{i, "invalid compact route"};
            }
            ++i;
        }
    }
    Response dispatch(Delivery& delivery, Site site) override {
        auto& request = delivery.request;
        auto ref = target(request.path);
        expect(!ref.has_query);
        auto path = routes.find(segments(ref.path));
        if (path == routes.end())
            return error(404);
        auto method = path->second.find(request.method);
        if (method == path->second.end()) {
            auto result = error(405);
            std::string allow;
            for (auto& p : path->second)
                allow += (allow.empty() ? "" : ", ") + p.first;
            result.headers.add("allow", allow);
            return result;
        }
        delivery.trace("match", text(ref.path));
        delivery.read(limits.bytes, site);
        auto input = record({{"user", visitor}, {"body", bytes(request.body)}});
        delivery.trace("handler");
        auto reply = run(method->second, input, site);
        expect(reply.kind == Kind::record && reply.scalar() && reply.get<Fields>().size() == 2, 500);
        Response result;
        auto status = index(field(reply, "status"));
        expect(status >= 200 && status <= 599, 500);
        result.status = static_cast<int>(status);
        result.body = octets(field(reply, "body"));
        result.headers.add("content-type", "application/json");
        return result;
    }
};
void preflight(const V& port, const V& paths, Site) {
    require(!handle<Host>(port)->gateway, "expected a compact HTTP listener");
    (void)Compact(field(paths, "routes"));
}
} // namespace
} // namespace hap::rt::lib::http
namespace hap::rt::lib {
HAP_RUNNER(listener,Compact, http::preflight) {
    auto listener = handle<http::Host>(a);
    if (listener->gateway)
        return outcome("denied");
    return http::configured([&] {
        auto service = std::make_shared<http::Compact>(field(b, "routes"));
        service->visitor = field(b, "user");
        return http::serve(listener, service, site);
    });
}
HAP_STD(test,WithServer) {
    const auto spec = field(b, "config");
    std::shared_ptr<http::Compact> service;
    try {
        service = std::make_shared<http::Compact>(field(spec, "routes"));
    } catch (const http::Invalid& e) {
        return e.value();
    }
    Fixture scope(spec);
    service->visitor = apply(field(b, "viewer"), spec, site);
    auto port = std::make_shared<http::Local>(service, scope);
    auto reply = run(field(spec, "run"), http::client(port, false), site);
    scope.log->add("drain");
    return scope.observed(reply);
}
} // namespace hap::rt::lib
