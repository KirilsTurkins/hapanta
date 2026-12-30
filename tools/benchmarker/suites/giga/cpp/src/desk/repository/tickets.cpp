#include "tickets.hpp"

namespace desk {
Ticket Tickets::find(int tenant, int id) {
    auto t =
        db.execute("SELECT owner_id,agent,priority,title,phase,revision FROM tickets WHERE tenant=? AND id=?",
                   tenant, id);
    if (t[0] == "NONE")
        throw Failure::missing;
    if (t.size() != 7 || t[0] != "ROW")
        throw Failure::storage;
    return {id, number(t[1]), number(t[2]), number(t[3]), t[4], t[5], number(t[6])};
}

void Tickets::insert(int tenant, const Ticket& t) {
    auto result = db.execute(
        "INSERT INTO tickets(tenant,id,owner_id,agent,priority,title,phase,revision) VALUES(?,?,?,?,?,?,?,?)",
        tenant, t.id, t.owner, t.agent, t.priority, t.title, t.state, t.revision);
    written(result, "DUP", Failure::duplicate_ticket);
}

void Tickets::update(int tenant, const Ticket& t) {
    auto result =
        db.execute("UPDATE tickets SET agent=?,phase=?,revision=? WHERE tenant=? AND id=? AND revision=?",
                   t.agent, t.state, t.revision, tenant, t.id, t.revision - 1);
    written(result, "NONE", Failure::stale);
}

Summary Tickets::summary(int tenant) {
    auto s = db.execute(
        "SELECT COUNT(CASE WHEN phase='claimed' THEN 1 END),COUNT(CASE WHEN phase='open' THEN 1 END),COUNT(CASE WHEN phase='resolved' THEN 1 END) FROM tickets WHERE tenant=?",
        tenant);
    if (s.size() != 4 || s[0] != "ROW")
        throw Failure::storage;
    return {number(s[1]), number(s[2]), number(s[3])};
}
} // namespace desk
