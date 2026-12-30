#include "ticket_controller.hpp"
#include "router.hpp"
#include "../domain/failure.hpp"

namespace desk {
Response TicketController::handle(const Request& req) {
    const auto r = route(req.path);
    if (r.method != req.method)
        throw Failure::method;
    User user{};
    if (r.target != Target::session) {
        user = tokens.verify(req.auth);
        if (!r.required.empty() && user.role != r.required)
            throw Failure::forbidden;
    }
    if (r.target == Target::summary)
        return {200, tickets.summary(user)};
    if (r.target == Target::read)
        return {200, tickets.read(user, r.id)};
    if (r.target == Target::session) {
        auto [id, key] = req.login();
        return {200, Response::Session{sessions.login(id, key)}};
    }
    if (r.target == Target::create)
        return {201, tickets.create(user, req.create())};
    return {200, tickets.change(user, r.id, r.action, req.change())};
}
} // namespace desk
