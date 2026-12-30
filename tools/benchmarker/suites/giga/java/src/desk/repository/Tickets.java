package desk.repository;

import desk.domain.Failure;
import desk.domain.tickets.Ticket;
import static desk.domain.Failure.Reason.*;

public record Tickets(Database db) {
    public Ticket find(int tenant, int id) {
        var t = db.query("SELECT owner_id,agent,priority,title,phase,revision FROM tickets WHERE tenant=? AND id=?",
                tenant, id);
        if (t[0].equals("NONE")) throw new Failure(NOT_FOUND);
        Database.row(t, 6);
        return new Ticket(id, Integer.parseInt(t[1]), Integer.parseInt(t[2]), Integer.parseInt(t[3]),
                t[4], t[5], Integer.parseInt(t[6]));
    }

    public void insert(int tenant, Ticket t) {
        Database.written(db.query("INSERT INTO tickets(tenant,id,owner_id,agent,priority,title,phase,revision) VALUES(?,?,?,?,?,?,?,?)",
                tenant, t.id(), t.owner(), t.agent(), t.priority(), t.title(), t.state(), t.revision()),
                "DUP", DUPLICATE_TICKET);
    }

    public void update(int tenant, Ticket t) {
        Database.written(db.query("UPDATE tickets SET agent=?,phase=?,revision=? WHERE tenant=? AND id=? AND revision=?",
                t.agent(), t.state(), t.revision(), tenant, t.id(), t.revision() - 1), "NONE", STALE_REVISION);
    }

    public Ticket.Summary summary(int tenant) {
        var s = db.query("SELECT COUNT(CASE WHEN phase='claimed' THEN 1 END),COUNT(CASE WHEN phase='open' THEN 1 END)," +
                "COUNT(CASE WHEN phase='resolved' THEN 1 END) FROM tickets WHERE tenant=?", tenant);
        Database.row(s, 3);
        return new Ticket.Summary(Integer.parseInt(s[1]), Integer.parseInt(s[2]), Integer.parseInt(s[3]));
    }
}
