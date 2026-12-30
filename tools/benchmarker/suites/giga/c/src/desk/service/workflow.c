#include "workflow.h"
#include "../repository/database.h"
#include "../repository/tickets.h"
#include "../repository/events.h"

DeskError summary(User user, int counts[3]) {
    return count_tickets(user.tenant, counts);
}

DeskError read_ticket(User user, int id, Ticket* out) {
    DeskError err = load_ticket(user.tenant, id, out);
    if (err == D_OK && user.role == MEMBER && out->owner != user.id)
        return D_FORBIDDEN;
    return err;
}

static DeskError save(User user, const Command* cmd, Ticket* t) {
    if (cmd->action == CREATE_TICKET) {
        *t = open_ticket(user, cmd);
        return insert_ticket(user.tenant, t);
    }
    DeskError err = read_ticket(user, cmd->id, t);
    if (err == D_OK)
        err = transition(t, user, cmd);
    return err == D_OK ? update_ticket(user.tenant, t) : err;
}

DeskError mutate(User user, const Command* cmd, Ticket* out) {
    DeskError err = transaction("BEGIN");
    if (err != D_OK)
        return err;
    err = save(user, cmd, out);
    if (err == D_OK)
        err = record_event(user, cmd->op, out);
    if (err == D_OK)
        err = transaction("COMMIT");
    if (err != D_OK && transaction("ROLLBACK") != D_OK)
        return D_STORAGE;
    return err;
}
