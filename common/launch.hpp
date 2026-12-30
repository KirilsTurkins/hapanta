#pragma once

#include <algorithm>
#include <iterator>
#include <string_view>

namespace hap::launch {
// Public launch slots are independent of the command that requests them.
inline constexpr std::string_view slots[]{
    "argv",      "clock",    "timer",    "lifecycle", "stdout",   "stdin",    "sink",     "source",
    "files",     "entropy",  "vault",    "logger",    "meter",    "tracer",   "window",   "picker",
    "clipboard", "database", "journal",  "migrate",   "snapshot", "recovery", "queue",    "operator",
    "gateway",   "server",   "client",   "exchange",  "identity", "env",      "spawn",    "resolver",
    "network",   "secure",   "analysis", "debug",     "system",   "user",     "terminal", "microphone",
    "speakers",  "screen",   "camera",   "ipc",       "serial",   "deploy"};
inline bool postgres_role(std::string_view role) {
    constexpr std::string_view stores[]{"database", "queue", "operator", "migrate", "recovery", "journal"};
    return std::ranges::find(stores, role) != std::end(stores);
}
inline bool known(std::string_view role) {
    return std::ranges::find(slots, role) != std::end(slots);
}
} // namespace hap::launch
