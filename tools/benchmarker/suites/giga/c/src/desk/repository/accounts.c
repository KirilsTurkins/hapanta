#include "accounts.h"
#include "database.h"
#include <string.h>

DeskError load_account(int id, Account* out) {
    Reply r;
    if (!query(&r, "SELECT tenant,kind,proof FROM accounts WHERE id=?\ti%d", id))
        return D_STORAGE;
    if (strcmp(r.fields[0], "NONE") == 0)
        return D_DENIED;
    if (r.count != 4 || strcmp(r.fields[0], "ROW") || !number(r.fields[1], &out->user.tenant) ||
        strlen(r.fields[3]) != 64)
        return D_STORAGE;
    out->user.id = id;
    out->user.role = strcmp(r.fields[2], "agent") == 0 ? AGENT : MEMBER;
    memcpy(out->proof, r.fields[3], 65);
    return D_OK;
}
