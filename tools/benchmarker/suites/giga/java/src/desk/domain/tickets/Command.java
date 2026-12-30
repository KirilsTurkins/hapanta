package desk.domain.tickets;

/** Ticket mutations carry an operation ID for the audit log. */
public sealed interface Command {
    int op();

    record Create(int id, int op, int priority, String title) implements Command {}
    record Change(int op, int revision) implements Command {}
}
