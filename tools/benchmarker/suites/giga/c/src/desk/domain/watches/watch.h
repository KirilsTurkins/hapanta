#pragma once
#include "../identity.h"

#include "filter.h"

// Storage bound. The configured per-connection limit may be smaller.
enum { WATCH_CAPACITY = 32 };

typedef struct {
    User owner;
    int id;
    Filter filter;
} Watch;
