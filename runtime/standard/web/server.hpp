#pragma once
#include "standard/web/http.hpp"
#include "standard/security/principal.hpp"

#include <set>

namespace hap::rt::lib::http {
using namespace std::chrono_literals;
struct Limits {
    size_t bytes = body_limit, active = 8, queue = 32, rate = 1000;
    std::chrono::nanoseconds interval = 1s, read = 10s, handle = 30s, write = 10s, drain = 10s;
};
struct Host final : Opaque {
    net::Endpoint local;
    net::Security tls;
    std::string authority, origin;
    Limits limits;
    size_t requests = 0;
    bool gateway = false, announce = false, diagnostics = false, development_certificate = false;
    explicit Host(std::string config, bool framework);
};
struct Delivery {
    Message request;
    Input input;
    net::Link link;
    std::string origin;
    std::shared_ptr<Journal> log;
    std::shared_ptr<Principal> user;
    std::string request_id, peer, route;
    Monotonic::time_point read_deadline = Monotonic::time_point::max();
    const std::map<int, std::string>* problems = nullptr;
    bool committed = false;
    bool fixture() const {
        return bool(log);
    }
    void trace(std::string event, V detail = unit()) const;
    void read(size_t bytes, Site site);
};
struct Application {
    Limits limits;
    std::string project, instance;
    virtual Response dispatch(Delivery& delivery, Site site) = 0;
    virtual ~Application() = default;
};
using Service = std::shared_ptr<Application>;
struct Invalid {
    size_t index;
    std::string reason;
    V value() const;
};
template <class F> V configured(F bind) {
    try {
        return bind();
    } catch (const Invalid& e) {
        return e.value();
    } catch (const Reject&) {
        return Invalid{0, "invalid request target"}.value();
    } catch (const std::invalid_argument&) {
        return Invalid{0, "invalid service description"}.value();
    } catch (const net::Error& e) {
        return tag("unavailable", text(e.kind));
    }
}
Response respond(Application& service, Delivery& delivery, Site site);
V serve(const std::shared_ptr<Host>& host, Service app, Site site);
struct Local final : Transport {
    // The fixture owns the application for the duration of its run.
    // Saved requests keep the lease and cannot extend that lifetime.
    std::weak_ptr<Application> service;
    std::shared_ptr<Journal> log;
    std::shared_ptr<Principal> principal;
    std::string origin = "https://fixture.local";
    std::mutex guard;
    std::string cookie;
    std::atomic<size_t> count{};
    bool disconnect = false;
    Local(const Service& plan, const Fixture& fixture);
    Input send(Message message, Site site) override;
    Response visit(Message message, Site site);
};
} // namespace hap::rt::lib::http
