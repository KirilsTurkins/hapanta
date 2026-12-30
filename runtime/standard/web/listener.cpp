#include "standard/web/server.hpp"
#include "standard/system/diagnostic_line.hpp"
#include "standard/security/grant.hpp"
#include "standard/data/unicode.hpp"
#include "common/json_quote.hpp"
#include "standard/data/codec.hpp"
#include "common/development.hpp"

#include <condition_variable>
#include <deque>
#include <iostream>
#include <sstream>
#include <thread>

namespace hap::rt::lib::http {
using namespace std::chrono;
Host::Host(std::string config, bool framework) : gateway(framework) {
    auto options = net::settings(config);
    if (config.empty())
        config = "http://127.0.0.1:8080";
    if (config.find("://") == config.npos)
        config = "http://" + config;
    Uri ref;
    require(!parse_uri(config, ref) && ref.has_authority && (ref.path.empty() || ref.path == "/") &&
                !ref.has_query && !ref.has_fragment && (ref.scheme == "http" || ref.scheme == "https"),
            "expected the listener's HTTP(S) origin");
    local = net::endpoint(ref.authority, ref.scheme == "https" ? 443 : 80, true);
    authority = lower_ascii(ref.authority);
    origin = ref.scheme + "://" + authority;
    static const std::set<std::string> valid{"cert",   "bytes", "ms",   "drainMs",  "requests",
                                             "active", "queue", "rate", "announce", "diagnostics"};
    for (auto& pair : options)
        require(valid.contains(pair.first), "unknown listener setting");
    if (ref.scheme == "https") {
        require(options["cert"] != "development" || local.host == "localhost",
                "the development certificate is only for localhost");
        development_certificate = options["cert"] == "development";
        tls = net::server_tls(options["cert"]);
    } else
        require(local.local() && !options.contains("cert"), "plain HTTP listeners require loopback");
    limits.bytes = net::bound(options, "bytes", body_limit, 1, 128u << 20);
    limits.active = net::bound(options, "active", 8, 1, 64);
    limits.queue = net::bound(options, "queue", 32, 1, 4096);
    limits.rate = net::bound(options, "rate", 1000, 1, 1000000);
    if (options.contains("ms")) {
        limits.read = limits.handle = limits.write =
            milliseconds(net::bound(options, "ms", 15000, 1, 300000));
    }
    limits.drain = milliseconds(net::bound(options, "drainMs", 10000, 1, 300000));
    requests = net::bound(options, "requests", 0, 1, 10000000);
    announce = net::bound(options, "announce", 0, 0, 1) != 0;
    diagnostics = net::bound(options, "diagnostics", 0, 0, 1) != 0;
}
namespace {
void handle_one(const Host& host, Application& app, net::Link link, const std::string& authority, Site site) {
    auto start = Monotonic::now();
    auto& limits = app.limits;
    Enter local(context);
    const auto parent = context.deadline;
    context.deadline = std::min(parent, start + limits.read);
    auto peer = link->peer();
    if (host.tls)
        link = host.tls->handshake(std::move(link));
    Delivery delivery;
    delivery.peer = std::move(peer);
    delivery.read_deadline = context.deadline;
    delivery.link = link;
    delivery.origin = std::string(host.tls ? "https://" : "http://") + authority;
    Response reply;
    try {
        delivery.input = receive(link, true, limits.bytes);
        delivery.request = delivery.input->head;
        auto requested = lower_ascii(delivery.request.headers.one("host"));
        expect(requested == authority, 421);
        context.deadline = std::min(parent, Monotonic::now() + limits.handle);
        reply = respond(app, delivery, site);
    } catch (const Reject& failure) {
        reply = error(failure.status);
    } catch (const Cancelled&) {
        reply = error(408);
    } catch (...) {
        reply = error(500);
    }
    if (!delivery.committed && !reply.started) {
        context.deadline = std::min(parent, Monotonic::now() + limits.write);
        write_response(link, reply, delivery.request.method == "HEAD");
    }
    if (host.diagnostics) {
        auto us = duration_cast<microseconds>(Monotonic::now() - start).count();
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << "{\"event\":\"request\",\"id\":\"" << delivery.request_id << "\",\"route\":";
        quote_json(out, delivery.route);
        out << ",\"status\":" << reply.status << ",\"microseconds\":" << us << '}';
        diagnostic_line(out.str());
    }
    link->finish();
}
struct Workers {
    std::mutex guard;
    std::condition_variable changed;
    std::deque<net::Link> waiting;
    std::stop_source cancel;
    size_t active = 0;
    bool closed = false;
    std::atomic<size_t> completed{}, failed{};
    std::vector<std::jthread> threads;
    void start(const Host& host, Application& app, const std::string& authority, Site site) {
        auto child = context;
        child.stop = cancel.get_token();
        child.ready = {};
        threads.reserve(app.limits.active);
        for (size_t i = 0; i < app.limits.active; ++i) {
            threads.emplace_back([this, &host, &app, authority, site, child] {
                Enter enter(child);
                for (;;) {
                    net::Link link;
                    {
                        std::unique_lock lock(guard);
                        changed.wait(lock, [&] { return closed || !waiting.empty(); });
                        if (waiting.empty())
                            return;
                        link = std::move(waiting.front());
                        waiting.pop_front();
                        ++active;
                    }
                    try {
                        Scope frame;
                        handle_one(host, app, link, authority, site);
                        ++completed;
                    } catch (...) {
                        ++failed;
                    }
                    std::lock_guard lock(guard);
                    --active;
                    changed.notify_all();
                }
            });
        }
    }
    bool push(net::Link link, size_t limit) {
        std::lock_guard lock(guard);
        if (waiting.size() >= limit)
            return false;
        waiting.push_back(std::move(link));
        changed.notify_one();
        return true;
    }
    void close(nanoseconds grace) {
        std::unique_lock lock(guard);
        closed = true;
        changed.notify_all();
        auto due = std::min(context.deadline, Monotonic::now() + grace);
        bool done = changed.wait_until(lock, due, [&] { return waiting.empty() && !active; });
        if (!done)
            waiting.clear();
        lock.unlock();
        if (!done)
            cancel.request_stop();
        threads.clear();
    }
    ~Workers() {
        if (!threads.empty())
            close(0ns);
    }
};
} // namespace
V serve(const std::shared_ptr<Host>& host, Service app, Site site) {
    auto& limits = app->limits;
    limits.bytes = std::min(limits.bytes, host->limits.bytes);
    limits.active = std::min(limits.active, host->limits.active);
    limits.queue = std::min(limits.queue, host->limits.queue);
    limits.read = std::min(limits.read, host->limits.read);
    limits.handle = std::min(limits.handle, host->limits.handle);
    limits.write = std::min(limits.write, host->limits.write);
    limits.drain = std::min(limits.drain, host->limits.drain);
    auto listener = net::listen(host->local, static_cast<int>(limits.queue));
    auto authority = host->local.port ? host->authority : listener->address.authority();
    development::Handle published;
    if (!app->project.empty()) {
        auto file = development::file_path(app->project).parent_path() / "connection.haplocal";
        auto certificate = host->tls->certificate();
        published = development::publish(file, {authority, app->instance, certificate});
        if (host->announce)
            std::cerr << "Local server certificate SHA-256 " << digest(certificate) << '\n';
    }
    Workers workers;
    std::stop_callback parent(context.stop, [&] { workers.cancel.request_stop(); });
    workers.start(*host, *app, authority, site);
    if (host->announce)
        std::cout << (host->tls ? "https://" : "http://") << authority << std::endl;
    ready();
    auto reset = Monotonic::now() + 1s;
    size_t accepted = 0, window = 0, rejected = 0;
    try {
        while (!stopping() && (!host->requests || accepted < host->requests)) {
            auto peer = listener->accept(25ms);
            if (!peer)
                continue;
            ++accepted;
            if (Monotonic::now() >= reset) {
                window = 0;
                reset = Monotonic::now() + 1s;
            }
            bool excess = ++window > host->limits.rate;
            if (!excess && workers.push(peer, limits.queue))
                continue;
            ++rejected;
            if (!host->tls) {
                try {
                    Enter bounded(context);
                    context.deadline = std::min(context.deadline, Monotonic::now() + 5ms);
                    write_response(peer, error(excess ? 429 : 503));
                } catch (...) {
                }
            }
        }
    } catch (const Cancelled&) {
    }
    listener.reset();
    workers.close(limits.drain);
    return tag("stopped", record({{"accepted", natural(accepted)},
                                  {"completed", natural(workers.completed.load())},
                                  {"failed", natural(workers.failed.load())},
                                  {"rejected", natural(rejected)}}));
}
} // namespace hap::rt::lib::http
namespace hap::rt::lib {
HAP_GRANT(server) {
    return resource(std::make_shared<http::Host>(value, false));
}
HAP_GRANT(gateway) {
    return resource(std::make_shared<http::Host>(value, true));
}
} // namespace hap::rt::lib
