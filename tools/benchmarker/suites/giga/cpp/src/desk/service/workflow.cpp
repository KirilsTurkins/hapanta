#include "workflow.hpp"
#include "../domain/failure.hpp"

namespace desk {
Ticket Workflow::read(const User& user, int id) {
    Ticket t = tickets.find(user.tenant, id);
    if (user.role == "member" && user.id != t.owner)
        throw Failure::forbidden;
    return t;
}

template <class Write> Ticket Workflow::mutate(const User& user, int op, Write write) {
    db.control("BEGIN");
    try {
        auto result = write();
        events.append(user, op, result);
        db.control("COMMIT");
        return result;
    } catch (...) {
        db.control("ROLLBACK");
        throw;
    }
}

Ticket Workflow::create(const User& user, const Create& command) {
    return mutate(user, command.op, [&] {
        Ticket t{command.id, user.id, 0, command.priority, std::string(command.title), "open", 1};
        tickets.insert(user.tenant, t);
        return t;
    });
}

Ticket Workflow::change(const User& user, int id, Action action, Change command) {
    return mutate(user, command.op, [&] {
        auto t = read(user, id);
        t.change(user, action, command.revision);
        tickets.update(user.tenant, t);
        return t;
    });
}
} // namespace desk
