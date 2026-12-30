package desk.service;

import desk.domain.Failure;
import desk.domain.Identity;
import desk.domain.tickets.Command;
import desk.domain.tickets.Ticket;
import java.util.function.Supplier;
import desk.repository.Database;
import desk.repository.Events;
import desk.repository.Tickets;
import static desk.domain.Failure.Reason.FORBIDDEN;

public final class Workflow {
    private final Database db;
    private final Tickets tickets;
    private final Events events;

    public Workflow(Database db) {
        this.db = db;
        this.tickets = new Tickets(db);
        this.events = new Events(db);
    }

    public Ticket.Summary summary(Identity user) { return tickets.summary(user.tenant()); }

    public Ticket read(Identity user, int id) {
        Ticket t = tickets.find(user.tenant(), id);
        if (!user.canRead(t.owner())) throw new Failure(FORBIDDEN);
        return t;
    }

    public Ticket create(Identity user, Command.Create command) {
        return mutate(user, command.op(), () -> {
            var t = Ticket.open(user, command.id(), command.priority(), command.title());
            tickets.insert(user.tenant(), t);
            return t;
        });
    }

    public Ticket change(Identity user, int id, String action, Command.Change command) {
        return mutate(user, command.op(), () -> {
            Ticket next = read(user, id).transition(user, action, command.revision());
            tickets.update(user.tenant(), next);
            return next;
        });
    }

    private Ticket mutate(Identity user, int op, Supplier<Ticket> write) {
        db.begin();
        try {
            Ticket saved = write.get();
            events.append(user, op, saved);
            db.commit();
            return saved;
        } catch (RuntimeException e) {
            db.rollback();
            throw e;
        }
    }
}
