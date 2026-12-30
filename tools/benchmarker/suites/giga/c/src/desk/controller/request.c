#include "request.h"
#include "../codec/json.h"
#include "../codec/xml.h"

static Media media_type(const char* type) {
    if (!strcmp(type, "application/json"))
        return MEDIA_JSON;
    if (!strcmp(type, "application/xml"))
        return MEDIA_XML;
    return MEDIA_OTHER;
}

int parse_headers(char* buffer, Request* req) {
    char* context = NULL;
    char* first = strtok_s(buffer, "\r\n", &context);
    if (!first)
        return -1;
    char* line = NULL;
    req->method = strtok_s(first, " ", &line);
    req->path = strtok_s(NULL, " ", &line);
    char* version = strtok_s(NULL, " ", &line);
    if (!version || strcmp(version, "HTTP/1.1"))
        return -1;
    req->auth = "";
    req->media = MEDIA_OTHER;
    req->accept = MEDIA_JSON;
    int size = -1;
    bool host = false;
    for (char* h = strtok_s(NULL, "\r\n", &context); h; h = strtok_s(NULL, "\r\n", &context)) {
        char* value = strstr(h, ": ");
        if (!value)
            return -1;
        *value = '\0';
        value += 2;
        if (!_stricmp(h, "Host"))
            host = !strcmp(value, "desk.test");
        else if (!_stricmp(h, "Authorization"))
            req->auth = value;
        else if (!_stricmp(h, "Content-Type"))
            req->media = media_type(value);
        else if (!_stricmp(h, "Accept"))
            req->accept = !strcmp(value, "*/*") ? MEDIA_JSON : media_type(value);
        else if (!_stricmp(h, "Content-Length")) {
            if (size != -1 || !*value || strspn(value, "0123456789") != strlen(value))
                return -1;
            size = (int)strtol(value, NULL, 10);
            if (size < 0 || size > 4096)
                return -1;
        }
    }
    return host ? size : -1;
}

typedef struct {
    const char* rest;
    bool xml, first;
} Form;

static bool begin(const Request* req, Form* form) {
    form->rest = req->body;
    form->xml = req->media == MEDIA_XML;
    form->first = true;
    return req->media != MEDIA_OTHER && consume(&form->rest, form->xml ? "<request>" : "{");
}

static bool field(Form* form, const char* name) {
    if (form->xml)
        return xml_tag(&form->rest, "<", name);
    if (!form->first && !consume(&form->rest, ","))
        return false;
    form->first = false;
    return consume(&form->rest, "\"") && consume(&form->rest, name) && consume(&form->rest, "\":");
}

static bool number(Form* form, const char* name, int* value) {
    return field(form, name) && identifier(&form->rest, value) &&
           (!form->xml || xml_tag(&form->rest, "</", name));
}

static bool text(Form* form, const char* name, char* value, size_t capacity) {
    if (!field(form, name))
        return false;
    if (!form->xml)
        return quoted(&form->rest, value, capacity);
    return xml_text(&form->rest, value, capacity) && xml_tag(&form->rest, "</", name);
}

static bool complete(const Form* form) {
    return !strcmp(form->rest, form->xml ? "</request>" : "}");
}

bool parse_login(const Request* req, int* id, char key[65]) {
    Form form;
    return begin(req, &form) && number(&form, "id", id) && text(&form, "key", key, 65) && complete(&form) &&
           strspn(key, "abcdef0123456789") == 64;
}

bool parse_command(const Request* req, Command* cmd) {
    Form form;
    if (!begin(req, &form))
        return false;
    if (cmd->action == CREATE_TICKET)
        return number(&form, "id", &cmd->id) && number(&form, "op", &cmd->op) &&
               number(&form, "priority", &cmd->priority) &&
               text(&form, "title", cmd->title, sizeof cmd->title) && complete(&form) && valid_creation(cmd);
    return number(&form, "op", &cmd->op) && number(&form, "revision", &cmd->revision) && complete(&form);
}

bool parse_filter(const Request* req, Filter* filter) {
    Form form;
    return begin(req, &form) && number(&form, "priority", &filter->priority) &&
           text(&form, "state", filter->state, sizeof filter->state) && complete(&form) &&
           valid_filter(filter);
}
