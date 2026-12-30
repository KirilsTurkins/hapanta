package desk.domain.tickets;

import desk.domain.Failure;
import desk.domain.Identity;

import static desk.domain.Failure.Reason.*;

public record Ticket(int id, int owner, int agent, int priority, String title, String state, int revision) {
    public record Summary(int claimed, int open, int resolved) {}

    public static Ticket open(Identity member, int id, int priority, String title) {
        return new Ticket(id, member.id(), 0, priority, title, "open", 1);
    }

    public Ticket transition(Identity user, String action, int expected) {
        if (action.equals("resolve") && agent != 0 && agent != user.id()) throw new Failure(FORBIDDEN);
        if (revision != expected) throw new Failure(STALE_REVISION);
        return switch (action + "/" + state) {
            case "claim/open" -> next("claimed", user.id());
            case "resolve/claimed" -> next("resolved", agent);
            case "reopen/resolved" -> next("open", 0);
            default -> throw new Failure(INVALID_STATE);
        };
    }

    private Ticket next(String phase, int assignee) {
        return new Ticket(id, owner, assignee, priority, title, phase, revision + 1);
    }
}
