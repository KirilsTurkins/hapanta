#include "database.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// All statement text is constant. Typed JDBC values follow as separate
// tab-delimited fields. The controller excludes tabs and newlines from text.
bool query(Reply* reply, const char* format, ...) {
    va_list args;
    va_start(args, format);
    int written = vfprintf(stdout, format, args);
    va_end(args);
    if (written < 0 || fputc('\n', stdout) == EOF || fflush(stdout) != 0)
        return false;
    if (!fgets(reply->text, sizeof reply->text, stdin) || !strchr(reply->text, '\n'))
        return false;
    char* context = NULL;
    reply->count = 0;
    for (char* s = strtok_s(reply->text, "\t\r\n", &context); s; s = strtok_s(NULL, "\t\r\n", &context)) {
        if (reply->count >= 7)
            return false;
        reply->fields[reply->count++] = s;
    }
    return reply->count > 0 && strcmp(reply->fields[0], "FAIL") != 0;
}

bool number(const char* s, int* out) {
    char* last;
    long n = strtol(s, &last, 10);
    if (*last != '\0' || n < 0 || n > 9999999)
        return false;
    *out = (int)n;
    return true;
}

DeskError written(const Reply* r, const char* conflict, DeskError problem) {
    if (strcmp(r->fields[0], "OK") == 0)
        return D_OK;
    if (strcmp(r->fields[0], conflict) == 0)
        return problem;
    return D_STORAGE;
}

DeskError transaction(const char* command) {
    Reply r;
    return query(&r, "%s", command) && strcmp(r.fields[0], "OK") == 0 ? D_OK : D_STORAGE;
}
