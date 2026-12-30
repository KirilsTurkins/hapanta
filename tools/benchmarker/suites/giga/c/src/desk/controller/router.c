#include "router.h"
#include "../codec/json.h"

static DeskError ticket_path(const char* path, Route* out) {
    if (!consume(&path, "/v1/tickets/") || !identifier(&path, &out->id))
        return D_MISSING;
    if (!*path) {
        out->target = READ_TICKET;
        return D_OK;
    }
    out->target = MUTATE;
    if (!strcmp(path, "/claim"))
        out->action = CLAIM;
    else if (!strcmp(path, "/resolve"))
        out->action = RESOLVE;
    else if (!strcmp(path, "/reopen"))
        out->action = REOPEN;
    else
        return D_MISSING;
    return D_OK;
}

DeskError route(const Request* req, Route* out) {
    if (!strcmp(req->path, "/v1/session"))
        out->target = LOGIN;
    else if (!strcmp(req->path, "/v1/summary"))
        out->target = SUMMARY;
    else if (!strcmp(req->path, "/v1/tickets"))
        *out = (Route){MUTATE, CREATE_TICKET, 0};
    else if (ticket_path(req->path, out) != D_OK)
        return D_MISSING;
    const char* method = out->target == SUMMARY || out->target == READ_TICKET ? "GET" : "POST";
    return !strcmp(req->method, method) ? D_OK : D_METHOD;
}

bool allowed(Role role, Route r) {
    if (r.target == READ_TICKET)
        return true;
    if (r.target == MUTATE && (r.action == CREATE_TICKET || r.action == REOPEN))
        return role == MEMBER;
    return role == AGENT;
}
