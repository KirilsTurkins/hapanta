#include "events.hpp"

namespace desk {
void Events::append(const User& user, int op, const Ticket& t) {
    auto result = db.execute("INSERT INTO events(tenant,op,ticket,actor,phase,revision) VALUES(?,?,?,?,?,?)",
                             user.tenant, op, t.id, user.id, t.state, t.revision);
    written(result, "DUP", Failure::duplicate_operation);
}
} // namespace desk
