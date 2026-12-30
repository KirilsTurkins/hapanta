#include "ticket.hpp"
#include "../failure.hpp"

namespace desk {
void Ticket::change(const User& user, Action action, int expected) {
    if (action == Action::resolve && agent && agent != user.id)
        throw Failure::forbidden;
    if (revision != expected)
        throw Failure::stale;
    if (action == Action::claim && state == "open") {
        state = "claimed";
        agent = user.id;
    } else if (action == Action::resolve && state == "claimed") {
        state = "resolved";
    } else if (action == Action::reopen && state == "resolved") {
        state = "open";
        agent = 0;
    } else
        throw Failure::invalid_state;
    ++revision;
}
} // namespace desk
