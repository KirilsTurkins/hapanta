#pragma once
#include "../domain/tickets/ticket.h"
#include "../domain/watches/watch.h"
#include <stdbool.h>

typedef enum {
    REPLY_ERROR,
    REPLY_SESSION,
    REPLY_TICKET,
    REPLY_SUMMARY,
    REPLY_WATCH,
    REPLY_MATCHES
} ReplyKind;

typedef struct {
    int status;
    ReplyKind kind;
    union {
        const char* error;
        char token[512];
        Ticket ticket;
        int counts[3];
        Watch watch;
        struct {
            int count, ids[WATCH_CAPACITY];
        } matches;
    };
} Response;

Response failure(DeskError err);
int encode_response(const Response* res, bool xml, char frame[1536]);
