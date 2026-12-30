#include "../api/server.h"
#include "settings.h"
#include <stdio.h>

int main(int argc, char** argv) {
    if (argc != 3)
        return 1;
    int limit = watch_limit();
    if (!limit) {
        fputs("invalid watches.limit in application.properties\n", stderr);
        return 1;
    }
    Keys keys = {argv[1], argv[2]};
    return serve(keys, limit);
}
