#include "watch_controller.h"
#include "../security/tokens.h"
#include "../codec/json.h"

Response handle_watch(Subscriptions* watches, Keys keys, const Request* req) {
    Watch watch = {0};
    const char* tail = req->path;
    if (!consume(&tail, "/v1/watches/"))
        return failure(D_MISSING);
    bool match = !strcmp(tail, "match");
    if (!match && (!identifier(&tail, &watch.id) || *tail))
        return failure(D_MISSING);
    bool put = !strcmp(req->method, "PUT"), remove = !strcmp(req->method, "DELETE");
    if (match ? strcmp(req->method, "POST") != 0 : (!put && !remove && strcmp(req->method, "GET")))
        return failure(D_METHOD);
    DeskError err = verify(keys, req->auth, &watch.owner);
    if (err != D_OK)
        return failure(err);
    if (watch.owner.role != AGENT)
        return failure(D_FORBIDDEN);
    bool created = false;
    if (put || match) {
        if (req->media == MEDIA_OTHER)
            return failure(D_MEDIA);
        if (!parse_filter(req, &watch.filter))
            return failure(D_INVALID);
        if (match) {
            Response out = {.status = 200, .kind = REPLY_MATCHES};
            out.matches.count = matching_ids(watches, watch.owner, watch.filter, out.matches.ids);
            return out;
        }
        err = put_watch(watches, watch, &created);
    } else {
        err = lookup_watch(watches, watch.owner, watch.id, remove, &watch);
    }
    if (err != D_OK)
        return failure(err);
    return (Response){.status = created ? 201 : 200, .kind = REPLY_WATCH, .watch = watch};
}
