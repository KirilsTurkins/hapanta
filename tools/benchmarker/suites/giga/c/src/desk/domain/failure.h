#pragma once

// Domain errors have one HTTP mapping, regardless of which layer detects them.
typedef enum {
    D_OK,
    D_INVALID,
    D_DENIED,
    D_FORBIDDEN,
    D_MISSING,
    D_METHOD,
    D_UNACCEPTABLE,
    D_MEDIA,
    D_DUP_TICKET,
    D_STALE,
    D_STATE,
    D_DUP_OP,
    D_WATCH_LIMIT,
    D_STORAGE
} DeskError;
