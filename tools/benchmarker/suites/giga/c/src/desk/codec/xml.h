#pragma once
#include "json.h"

// The ordered desk fields only allow scalar text. No other markup is interpreted.
static inline bool xml_tag(const char** cursor, const char* prefix, const char* name) {
    return consume(cursor, prefix) && consume(cursor, name) && consume(cursor, ">");
}

static inline bool xml_text(const char** cursor, char* dest, size_t cap) {
    size_t n = strcspn(*cursor, "<");
    if (!n || n >= cap || (*cursor)[n] != '<')
        return false;
    memcpy(dest, *cursor, n);
    dest[n] = '\0';
    *cursor += n;
    return true;
}
