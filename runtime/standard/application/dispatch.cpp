#include "standard/web/server.hpp"
#include "standard/security/security.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::http {
V Invalid::value() const {
    return tag("invalidRoutes", record({{"position", natural(index)}, {"reason", text(reason)}}));
}
void Delivery::trace(std::string event, V detail) const {
    if (log)
        log->add(std::move(event), std::move(detail));
}
void Delivery::read(size_t bytes, Site site) {
    Enter limited(context);
    context.deadline = std::min(context.deadline, read_deadline);
    context.poll();
    if (input) {
        input->constrain(bytes);
        request.body = input->collect();
    } else if (request.streamed()) {
        for (;;) {
            Scope frame;
            auto event = pull(request.source, site);
            if (has(event, "end"))
                break;
            expect(has(event, "item"));
            auto chunk = octets(field(event, "item"));
            expect(!chunk.empty());
            expect(chunk.size() <= bytes - request.body.size(), 413);
            request.body += chunk;
        }
    }
    expect(request.body.size() <= bytes, 413);
    trace("read", natural(request.body.size()));
}
Response respond(Application& service, Delivery& delivery, Site site) {
    Response reply;
    try {
        context.poll();
        auto& request = delivery.request;
        delivery.trace("request", text(request.method));
        if (delivery.request_id.empty())
            delivery.request_id = random_hex(16);
        reply = service.dispatch(delivery, site);
        context.poll();
        expect(reply.status >= 100 && reply.status < 600, 500);
        expect(reply.body.size() <= service.limits.bytes, 500);
        if (reply.status == 204 || reply.status == 205 || reply.status == 304)
            expect(reply.body.empty(), 500);
    } catch (const Reject& failure) {
        reply = error(failure.status);
    } catch (const Cancelled&) {
        reply = error(504);
    } catch (const net::Error&) {
        reply = error(400);
    } catch (...) {
        reply = error(500);
    }
    if (delivery.committed)
        reply.started = true;
    if (!reply.started) {
        if (delivery.problems && reply.status >= 400 && reply.body.empty()) {
            auto found = delivery.problems->find(reply.status);
            if (found != delivery.problems->end() && found->second.size() <= service.limits.bytes) {
                reply.headers.add("content-type", "application/problem+json");
                reply.body = found->second;
            }
        }
        reply.headers.add("x-request-id", delivery.request_id);
        delivery.trace("commit", integer(reply.status));
    }
    delivery.trace("complete", integer(reply.status));
    return reply;
}
Local::Local(const Service& plan, const Fixture& fixture) : service(plan), log(fixture.log) {
    life = fixture.life;
    limit = plan->limits.bytes;
}
Response Local::visit(Message message, Site site) {
    life->check();
    auto app = service.lock();
    require(bool(app), "borrowed capability used outside its scope");
    Delivery delivery;
    {
        std::lock_guard lock(guard);
        if (!cookie.empty())
            message.headers.add("cookie", cookie);
    }
    delivery.request = std::move(message);
    delivery.origin = origin;
    delivery.log = log;
    delivery.user = principal;
    delivery.request_id = "fixture-" + std::to_string(++count);
    auto reply = respond(*app, delivery, site);
    if (reply.headers.contains("set-cookie")) {
        auto updated = reply.headers.one("set-cookie");
        std::lock_guard lock(guard);
        cookie = updated.find("Max-Age=0") != updated.npos ? "" : updated.substr(0, updated.find(';'));
    }
    if (delivery.request.method == "HEAD")
        reply.body.clear();
    return reply;
}
Input Local::send(Message message, Site site) {
    auto reply = visit(std::move(message), site);
    if (disconnect) {
        log->add("disconnect");
        throw net::Error("disconnected", 1);
    }
    return memory(std::move(reply));
}
} // namespace hap::rt::lib::http
