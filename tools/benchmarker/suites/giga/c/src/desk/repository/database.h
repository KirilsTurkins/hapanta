#pragma once
#include "../domain/failure.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char text[512];
    const char* fields[7];
    size_t count;
} Reply;

bool query(Reply* reply, const char* format, ...);
bool number(const char* s, int* out);
DeskError written(const Reply* r, const char* conflict, DeskError problem);
DeskError transaction(const char* command);
