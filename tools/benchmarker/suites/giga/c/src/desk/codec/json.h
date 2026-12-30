#pragma once
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// The JSON profile permits no whitespace or escape sequences. Advance a
// single bounded, NUL-terminated cursor and require exact literals.
static inline bool consume(const char** cursor, const char* prefix) {
    size_t n = strlen(prefix);
    if (strncmp(*cursor, prefix, n) != 0)
        return false;
    *cursor += n;
    return true;
}
static inline bool identifier(const char** cursor, int* out) {
    size_t n = strspn(*cursor, "0123456789");
    if (!n || n > 6 || **cursor == '0')
        return false;
    *out = (int)strtol(*cursor, NULL, 10);
    *cursor += n;
    return true;
}
static inline bool quoted(const char** cursor, char* dest, size_t cap) {
    if (!consume(cursor, "\""))
        return false;
    size_t n = strcspn(*cursor, "\"");
    if (!n || n >= cap || (*cursor)[n] != '"')
        return false;
    memcpy(dest, *cursor, n);
    dest[n] = '\0';
    *cursor += n + 1;
    return true;
}
