#include "events.h"
#include "database.h"

DeskError record_event(User user, int op, const Ticket* t) {
    Reply r;
    if (!query(&r,
               "INSERT INTO events(tenant,op,ticket,actor,phase,revision) VALUES(?,?,?,?,?,?)"
               "\ti%d\ti%d\ti%d\ti%d\ts%s\ti%d",
               user.tenant, op, t->id, user.id, t->state, t->revision))
        return D_STORAGE;
    return written(&r, "DUP", D_DUP_OP);
}
