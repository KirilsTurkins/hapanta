#pragma once
#include <iostream>
#include <mutex>
#include <string_view>

namespace hap::rt::lib {
// All request, log, metric and trace records share stderr. Keep formatting
// outside the lock and publish each complete record through the same gate.
inline bool diagnostic_line(std::string_view line) noexcept {
    static std::mutex guard;
    try {
        std::lock_guard lock(guard);
        std::cerr << line << '\n';
        return bool(std::cerr);
    } catch (const std::exception&) {
        return false;
    }
}
} // namespace hap::rt::lib
