#pragma once
#include "../domain/tickets/ticket.h"
#include "../domain/watches/filter.h"
#include <stdbool.h>

typedef enum { MEDIA_JSON, MEDIA_XML, MEDIA_OTHER } Media;

typedef struct {
    const char *method, *path, *auth, *body;
    Media media, accept;
} Request;

int parse_headers(char* buffer, Request* req);
bool parse_login(const Request* req, int* id, char key[65]);
bool parse_command(const Request* req, Command* cmd);
bool parse_filter(const Request* req, Filter* filter);
