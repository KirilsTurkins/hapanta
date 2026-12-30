#include "ticket.h"
#include <string.h>

Ticket open_ticket(User user, const Command* cmd) {
    Ticket t = {cmd->id, user.id, 0, cmd->priority, 1, "", "open"};
    strcpy_s(t.title, sizeof t.title, cmd->title);
    return t;
}

DeskError transition(Ticket* t, User user, const Command* cmd) {
    if (cmd->action == RESOLVE && t->agent != 0 && t->agent != user.id)
        return D_FORBIDDEN;
    if (cmd->revision != t->revision)
        return D_STALE;

    if (cmd->action == CLAIM && strcmp(t->state, "open") == 0) {
        strcpy_s(t->state, sizeof t->state, "claimed");
        t->agent = user.id;
    } else if (cmd->action == RESOLVE && strcmp(t->state, "claimed") == 0) {
        strcpy_s(t->state, sizeof t->state, "resolved");
    } else if (cmd->action == REOPEN && strcmp(t->state, "resolved") == 0) {
        strcpy_s(t->state, sizeof t->state, "open");
        t->agent = 0;
    } else
        return D_STATE;
    ++t->revision;
    return D_OK;
}
