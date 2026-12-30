#include "standard/web/gateway.hpp"
#include "standard/data/exports.hpp"
#include <utility>

namespace hap::rt::lib::http {
namespace {
struct Session final : Opaque {
    V driver;
    std::string input;
    size_t position = 0;
    net::Link link;
    std::shared_ptr<auth::Binding> actor;
    std::mutex guard;
    std::string events;
    bool closed = false, duplex = false;
    size_t max_message = 0;
    Limits limits;
    void write(const V& data) {
        link->write(octet_view(data));
    }
    void finish(bool revoked, const std::string& reason, Site site) {
        if (std::exchange(closed, true))
            return;
        if (duplex)
            write(apply(field(driver, "finish"), flag(revoked), text(reason), site));
    }
    V send(const V& arg, Site site) {
        bool binary = arg.kind == Kind::u8;
        auto event = binary ? std::string{} : string(arg);
        auto n = binary ? octet_view(arg).size() : event.size();
        if (n > max_message)
            return tag("limit", natural(max_message));
        if (duplex)
            write(apply(field(driver, "send"), arg, site));
        else {
            if (binary || !event.ends_with("\n\n") || event.find('\r') != event.npos)
                return outcome("invalidEvent");
            if (link)
                link->write(event);
            else {
                if (events.size() + n > limits.bytes)
                    return tag("limit", natural(limits.bytes));
                events += event;
            }
        }
        return tag("sent", natural(n));
    }
    // Consume the bytes read ahead by HTTP first. Never return more than
    // requested, even when several messages arrived in the same read.
    V take(size_t n) {
        require(n > 0 && n <= max_message + 1024, "invalid duplex read size");
        std::string part;
        part.reserve(n);
        while (part.size() < n) {
            if (position == input.size()) {
                input = link->read(16384);
                position = 0;
                if (input.empty())
                    throw net::Error("closed");
            }
            auto amount = std::min(n - part.size(), input.size() - position);
            part.append(input, position, amount);
            position += amount;
        }
        return bytes(part);
    }
    V receive(Site site) {
        if (!duplex)
            return outcome("oneWay");
        // Hold the actor lease, lock and original absolute deadline over
        // all steps, including any intervening control replies.
        auto step = apply(field(driver, "start"), natural(max_message), site);
        const auto next = field(driver, "advance");
        for (;;) {
            context.poll();
            if (has(step, "write"))
                write(field(step, "write"));
            if (has(step, "reply")) {
                closed = boolean(field(step, "closed"));
                return field(step, "reply");
            }
            auto data = take(count(field(step, "need")));
            step = apply(next, field(step, "state"), data, site);
        }
    }
};
enum class Action { send, receive, close };
V operate(const V& channel, const V& arg, Action action, Site site) {
    auto session = handle<Session>(channel);
    session->actor->life->check();
    std::unique_lock lock(session->guard, std::try_to_lock);
    if (!lock.owns_lock())
        return outcome("busy");
    if (session->closed)
        return outcome("closed");
    Enter bound(context);
    auto wait = action == Action::receive ? session->limits.read : session->limits.write;
    context.deadline = std::min(context.deadline, Monotonic::now() + wait);
    try {
        if (!session->actor->active()) {
            session->finish(true, "", site);
            return outcome("revoked");
        }
        if (action == Action::send)
            return session->send(arg, site);
        if (action == Action::receive) {
            auto reply = session->receive(site);
            if (!session->actor->active()) {
                session->finish(true, "", site);
                return outcome("revoked");
            }
            return reply;
        }
        auto reason = arg.kind == Kind::unit ? "" : string(arg);
        if (reason.size() > 123)
            return outcome("invalidReason");
        session->finish(false, reason, site);
        return outcome("closed");
    } catch (const net::Error&) {
        session->closed = true;
        return outcome("disconnected");
    } catch (const Cancelled&) {
        if (context.stop.stop_requested())
            throw;
        session->closed = true;
        return outcome("expired");
    }
}
} // namespace
Response live(const Endpoint& endpoint, Delivery& delivery, const std::shared_ptr<auth::Binding>& actor,
              const Limits& limits, const V& driver, Site site) {
    auto session = std::make_shared<Session>();
    session->actor = actor;
    session->link = delivery.link;
    session->limits = limits;
    session->max_message = std::min<size_t>(limits.bytes, 1 << 20);
    session->duplex = endpoint.kind == "socket";
    Response reply;
    if (session->duplex) {
        expect(!delivery.fixture(), 426);
        expect(delivery.input->complete);
        const auto& request = delivery.request;
        auto http = record({{"method", text(request.method)}, {"fields", request.headers.as_value()}});
        auto result = apply(field(driver, "upgrade"), http, site);
        expect(has(result, "response"));
        const auto response = field(result, "response");
        reply.status = 101;
        for (const auto& entry : items(field(response, "fields")))
            reply.headers.add(string(field(entry, "name")), string(field(entry, "value")));
        session->input = delivery.input->release();
        session->driver = driver;
        delivery.committed = true;
        session->link->write(status_line(reply.status) + reply.headers.wire());
    } else {
        expect(!delivery.request.headers.contains("last-event-id"), 409);
        reply.headers.add("content-type", "text/event-stream; charset=utf-8");
        reply.headers.add("cache-control", "no-store");
        if (session->link) {
            reply.headers.add("connection", "close");
            reply.headers.add("x-content-type-options", "nosniff");
            auto head = status_line(200) + reply.headers.wire();
            delivery.committed = true;
            session->link->write(head);
        }
    }
    auto borrowed = record({{"kind", text(endpoint.kind)}, {"channel", resource(session)}});
    delivery.trace("handler");
    auto work = apply(endpoint.action, borrowed, site);
    expect(work.kind == Kind::request, 500);
    (void)await_reply(work, site);
    session->finish(false, "", site);
    reply.started = delivery.committed;
    reply.body = std::move(session->events);
    return reply;
}
} // namespace hap::rt::lib::http
namespace hap::rt::lib {
HAP_STD(server,Receive) {
    return http::operate(a, b, http::Action::receive, site);
}
HAP_STD(server,Send) {
    return http::operate(a, b, http::Action::send, site);
}
HAP_STD(server,Close) {
    return http::operate(a, b, http::Action::close, site);
}
} // namespace hap::rt::lib
