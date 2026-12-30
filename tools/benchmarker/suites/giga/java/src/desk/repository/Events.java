package desk.repository;

import desk.domain.Identity;
import desk.domain.tickets.Ticket;
import static desk.domain.Failure.Reason.DUPLICATE_OPERATION;

public record Events(Database db) {
    public void append(Identity p, int op, Ticket t) {
        Database.written(db.query("INSERT INTO events(tenant,op,ticket,actor,phase,revision) VALUES(?,?,?,?,?,?)",
                p.tenant(), op, t.id(), p.id(), t.state(), t.revision()), "DUP", DUPLICATE_OPERATION);
    }
}
