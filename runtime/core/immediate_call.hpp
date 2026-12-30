#pragma once

#include "core/value.hpp"

namespace hap::rt {
// A performed call requires a request. Stateful transitions may instead
// return their next state and reply directly.
enum class ReplyMode { request, either };
V invoke_now(P fn, P left, P right, Site call, Site performed, ReplyMode mode);
} // namespace hap::rt
