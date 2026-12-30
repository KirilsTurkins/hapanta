#include "tickets.h"
#include "database.h"
#include <string.h>

DeskError load_ticket(int tenant, int id, Ticket* t) {
    Reply r;
    if (!query(
            &r,
            "SELECT owner_id,agent,priority,title,phase,revision FROM tickets WHERE tenant=? AND id=?\ti%d\ti%d",
            tenant, id))
        return D_STORAGE;
    if (strcmp(r.fields[0], "NONE") == 0)
        return D_MISSING;
    if (r.count != 7 || strcmp(r.fields[0], "ROW") || !number(r.fields[1], &t->owner) ||
        !number(r.fields[2], &t->agent) || !number(r.fields[3], &t->priority) ||
        !number(r.fields[6], &t->revision) || strlen(r.fields[4]) >= sizeof t->title ||
        strlen(r.fields[5]) >= sizeof t->state)
        return D_STORAGE;
    t->id = id;
    strcpy_s(t->title, sizeof t->title, r.fields[4]);
    strcpy_s(t->state, sizeof t->state, r.fields[5]);
    return D_OK;
}

DeskError insert_ticket(int tenant, const Ticket* t) {
    Reply r;
    if (!query(
            &r,
            "INSERT INTO tickets(tenant,id,owner_id,agent,priority,title,phase,revision) VALUES(?,?,?,?,?,?,?,?)"
            "\ti%d\ti%d\ti%d\ti%d\ti%d\ts%s\ts%s\ti%d",
            tenant, t->id, t->owner, t->agent, t->priority, t->title, t->state, t->revision))
        return D_STORAGE;
    return written(&r, "DUP", D_DUP_TICKET);
}

DeskError update_ticket(int tenant, const Ticket* t) {
    Reply r;
    if (!query(&r,
               "UPDATE tickets SET agent=?,phase=?,revision=? WHERE tenant=? AND id=? AND revision=?"
               "\ti%d\ts%s\ti%d\ti%d\ti%d\ti%d",
               t->agent, t->state, t->revision, tenant, t->id, t->revision - 1))
        return D_STORAGE;
    return written(&r, "NONE", D_STALE);
}

DeskError count_tickets(int tenant, int counts[3]) {
    Reply r;
    if (!query(&r,
               "SELECT COUNT(CASE WHEN phase='claimed' THEN 1 END),COUNT(CASE WHEN phase='open' THEN 1 END),"
               "COUNT(CASE WHEN phase='resolved' THEN 1 END) FROM tickets WHERE tenant=?\ti%d",
               tenant))
        return D_STORAGE;
    if (r.count != 4 || strcmp(r.fields[0], "ROW"))
        return D_STORAGE;
    for (int i = 0; i < 3; i++)
        if (!number(r.fields[i + 1], &counts[i]))
            return D_STORAGE;
    return D_OK;
}
