#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include "server.h"
#include "../controller/ticket_controller.h"
#include "../controller/watch_controller.h"
#include <threads.h>
#include <stdio.h>
#include <string.h>

static bool respond(SOCKET peer, const Response* res, Media accept) {
    char frame[1536];
    int size = encode_response(res, accept == MEDIA_XML, frame);
    if (size < 0)
        return false;
    for (int sent = 0; sent < size;) {
        int n = send(peer, frame + sent, size - sent, 0);
        if (n <= 0)
            return false;
        sent += n;
    }
    return true;
}

typedef struct {
    SOCKET peer;
    Keys keys;
    int watch_limit;
    mtx_t* database;
} Client;

static int connection(void* context) {
    Client* client = context;
    SOCKET peer = client->peer;
    Subscriptions watches = {.limit = client->watch_limit};
    BOOL yes = TRUE;
    if (setsockopt(peer, IPPROTO_TCP, TCP_NODELAY, (const char*)&yes, sizeof yes))
        return 1;
    for (;;) {
        char buffer[8192 + 4096 + 1];
        int used = 0;
        char* end = NULL;
        while (!end) {
            if (used == 8192)
                return 1;
            int n = recv(peer, buffer + used, 8192 - used, 0);
            if (!n && !used)
                return 0;
            if (n <= 0)
                return 1;
            used += n;
            buffer[used] = '\0';
            end = strstr(buffer, "\r\n\r\n");
        }
        *end = '\0';
        Request req = {0};
        int size = parse_headers(buffer, &req);
        int start = (int)(end - buffer) + 4;
        if (size < 0 || used > start + size)
            return 1;
        while (used < start + size) {
            int n = recv(peer, buffer + used, start + size - used, 0);
            if (n <= 0)
                return 1;
            used += n;
        }
        buffer[used] = '\0';
        req.body = buffer + start;
        if (strlen(req.body) != (size_t)size)
            return 1;
        Response result;
        if (req.accept == MEDIA_OTHER) {
            result = failure(D_UNACCEPTABLE);
        } else if (!strncmp(req.path, "/v1/watches/", sizeof("/v1/watches/") - 1)) {
            result = handle_watch(&watches, client->keys, &req);
        } else {
            // The ticket service owns one transaction at a time on the JDBC pipe.
            if (mtx_lock(client->database) != thrd_success)
                return 1;
            result = handle_ticket(client->keys, &req);
            if (mtx_unlock(client->database) != thrd_success)
                return 1;
        }
        if (!respond(peer, &result, req.accept))
            return 1;
    }
}

static int serve_clients(SOCKET listener, Keys keys, int watch_limit) {
    mtx_t database;
    if (mtx_init(&database, mtx_plain) != thrd_success)
        return 1;
    int status = 1;
    Client first = {accept(listener, NULL, NULL), keys, watch_limit, &database};
    if (first.peer != INVALID_SOCKET) {
        Client second = {accept(listener, NULL, NULL), keys, watch_limit, &database};
        if (second.peer != INVALID_SOCKET) {
            thrd_t worker;
            if (thrd_create(&worker, connection, &first) == thrd_success) {
                int first_status = 1;
                status = connection(&second);
                if (thrd_join(worker, &first_status) != thrd_success || first_status)
                    status = 1;
            }
            closesocket(second.peer);
        }
        closesocket(first.peer);
    }
    mtx_destroy(&database);
    return status;
}

int serve(Keys keys, int watch_limit) {
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data))
        return 1;
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in local = {0};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = sizeof local, exit_code = 1;
    if (listener != INVALID_SOCKET && !bind(listener, (struct sockaddr*)&local, len) &&
        !listen(listener, 2) && !getsockname(listener, (struct sockaddr*)&local, &len)) {
        fprintf(stderr, "READY %u\n", (unsigned)ntohs(local.sin_port));
        fflush(stderr);
        exit_code = serve_clients(listener, keys, watch_limit);
    }
    if (listener != INVALID_SOCKET)
        closesocket(listener);
    WSACleanup();
    return exit_code;
}
