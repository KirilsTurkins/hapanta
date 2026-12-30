#include "ticket_controller.h"
#include "router.h"
#include "../security/tokens.h"
#include "../service/sessions.h"
#include "../service/workflow.h"
#include <string.h>

static Response login(Keys keys, const Request* req) {
    int id;
    char key[65];
    if (!parse_login(req, &id, key))
        return failure(D_INVALID);
    Response out = {.status = 200, .kind = REPLY_SESSION};
    DeskError err = session(keys, id, key, out.token);
    return err == D_OK ? out : failure(err);
}

Response handle_ticket(Keys keys, const Request* req) {
    Route r = {0};
    DeskError err = route(req, &r);
    if (err != D_OK)
        return failure(err);
    User user = {0};
    if (r.target != LOGIN) {
        err = verify(keys, req->auth, &user);
        if (err != D_OK)
            return failure(err);
        if (!allowed(user.role, r))
            return failure(D_FORBIDDEN);
    }
    if (!strcmp(req->method, "POST") && req->media == MEDIA_OTHER)
        return failure(D_MEDIA);
    if (r.target == LOGIN)
        return login(keys, req);
    if (r.target == SUMMARY) {
        Response out = {.status = 200, .kind = REPLY_SUMMARY};
        err = summary(user, out.counts);
        return err == D_OK ? out : failure(err);
    }
    Response out = {.status = 200, .kind = REPLY_TICKET};
    if (r.target == READ_TICKET) {
        err = read_ticket(user, r.id, &out.ticket);
    } else {
        Command cmd = {.action = r.action, .id = r.id};
        if (!parse_command(req, &cmd))
            return failure(D_INVALID);
        err = mutate(user, &cmd, &out.ticket);
        if (cmd.action == CREATE_TICKET)
            out.status = 201;
    }
    return err == D_OK ? out : failure(err);
}
