#pragma once

namespace desk {
enum class Failure {
    invalid,
    denied,
    forbidden,
    missing,
    method,
    unacceptable,
    media,
    duplicate_ticket,
    stale,
    invalid_state,
    duplicate_operation,
    watch_limit,
    storage
};
} // namespace desk
