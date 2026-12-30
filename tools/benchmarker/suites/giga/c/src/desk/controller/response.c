#include "response.h"
#include <stdio.h>
#include <string.h>

Response failure(DeskError error) {
    static const struct {
        int status;
        const char* name;
    } errors[] = {[D_INVALID] = {400, "invalid_body"},       [D_DENIED] = {401, "unauthenticated"},
                  [D_FORBIDDEN] = {403, "forbidden"},        [D_MISSING] = {404, "not_found"},
                  [D_METHOD] = {405, "method_not_allowed"},  [D_UNACCEPTABLE] = {406, "not_acceptable"},
                  [D_MEDIA] = {415, "unsupported_media"},    [D_DUP_TICKET] = {409, "duplicate_ticket"},
                  [D_STALE] = {409, "stale_revision"},       [D_STATE] = {409, "invalid_state"},
                  [D_DUP_OP] = {409, "duplicate_operation"}, [D_WATCH_LIMIT] = {409, "watch_limit"},
                  [D_STORAGE] = {500, "storage_error"}};
    return (Response){.status = errors[error].status, .kind = REPLY_ERROR, .error = errors[error].name};
}

static int render_ids(const Response* res, bool xml, char* body, size_t cap) {
    int pos = snprintf(body, cap, "%s", xml ? "<response><ids>" : "{\"ids\":[");
    for (int i = 0; i < res->matches.count; i++) {
        if (pos < 0 || (size_t)pos >= cap)
            return -1;
        const char* format = xml ? "<id>%d</id>" : (i ? ",%d" : "%d");
        int n = snprintf(body + pos, cap - pos, format, res->matches.ids[i]);
        if (n < 0)
            return -1;
        pos += n;
    }
    if (pos < 0 || (size_t)pos >= cap)
        return -1;
    int tail = snprintf(body + pos, cap - pos, "%s", xml ? "</ids></response>" : "]}");
    return tail < 0 ? -1 : pos + tail;
}

// All strings are bounded ASCII scalars validated at the domain boundary.
static int render_body(const Response* res, bool xml, char* body, size_t cap) {
    switch (res->kind) {
    case REPLY_ERROR:
        return snprintf(body, cap, xml ? "<response><error>%s</error></response>" : "{\"error\":\"%s\"}",
                        res->error);
    case REPLY_SESSION:
        return snprintf(body, cap, xml ? "<response><token>%s</token></response>" : "{\"token\":\"%s\"}",
                        res->token);
    case REPLY_TICKET: {
        const Ticket* t = &res->ticket;
        const char* format =
            xml ? "<response><agent>%d</agent><id>%d</id><owner>%d</owner><priority>%d</priority>"
                  "<revision>%d</revision><state>%s</state><title>%s</title></response>"
                : "{\"agent\":%d,\"id\":%d,\"owner\":%d,\"priority\":%d,\"revision\":%d,\"state\":\"%s\",\"title\":\"%s\"}";
        return snprintf(body, cap, format, t->agent, t->id, t->owner, t->priority, t->revision, t->state,
                        t->title);
    }
    case REPLY_SUMMARY:
        return snprintf(
            body, cap,
            xml ? "<response><claimed>%d</claimed><open>%d</open><resolved>%d</resolved></response>"
                : "{\"claimed\":%d,\"open\":%d,\"resolved\":%d}",
            res->counts[0], res->counts[1], res->counts[2]);
    case REPLY_WATCH:
        return snprintf(body, cap,
                        xml ? "<response><id>%d</id><priority>%d</priority><state>%s</state></response>"
                            : "{\"id\":%d,\"priority\":%d,\"state\":\"%s\"}",
                        res->watch.id, res->watch.filter.priority, res->watch.filter.state);
    case REPLY_MATCHES:
        return render_ids(res, xml, body, cap);
    }
    return -1;
}

static const char* reason(int code) {
    switch (code) {
    case 200:
        return "OK";
    case 201:
        return "Created";
    case 400:
        return "Bad Request";
    case 401:
        return "Unauthorized";
    case 403:
        return "Forbidden";
    case 404:
        return "Not Found";
    case 405:
        return "Method Not Allowed";
    case 406:
        return "Not Acceptable";
    case 409:
        return "Conflict";
    case 415:
        return "Unsupported Media Type";
    default:
        return "Internal Server Error";
    }
}

int encode_response(const Response* res, bool xml, char frame[1536]) {
    char body[1024];
    int length = render_body(res, xml, body, sizeof body);
    if (length <= 0 || (size_t)length >= sizeof body)
        return -1;
    const char* type = xml ? "application/xml" : "application/json";
    const char* challenge = res->status == 401 ? "WWW-Authenticate: Bearer realm=\"desk\"\r\n" : "";
    int size = snprintf(frame, 1536, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\n%s\r\n%s",
                        res->status, reason(res->status), type, length, challenge, body);
    return size > 0 && size < 1536 ? size : -1;
}
