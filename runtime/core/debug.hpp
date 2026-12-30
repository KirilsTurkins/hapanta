#pragma once

#include "core/value.hpp"

namespace hap::rt {
inline thread_local bool debug_attached = false;

// Ordinary native calls leave no trace. An attached thread records
// source frames as they enter and unwinds them even when a request faults.
struct DebugFrame {
    DebugFrame* caller{};
    P captures{};
    const char* file{};
    const char* name{};
    unsigned line{}, column{}, end_line{}, end_column{};
    uint64_t point{};
    P locals{};
    inline static thread_local DebugFrame* current = nullptr;
    explicit DebugFrame(P environment = nullptr) : captures(environment) {
        if (debug_attached) {
            caller = current;
            current = this;
        }
    }
    ~DebugFrame() {
        if (current == this)
            current = caller;
    }
};
void init_debugger();
} // namespace hap::rt
