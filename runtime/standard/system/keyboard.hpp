#pragma once
#include <atomic>

namespace hap::rt::lib {
// A raw read and a screen session compete for the same process input.
// Acquisition is nonblocking, including reentry from the client verb.
struct Keyboard {
    inline static std::atomic_flag occupied{};
    bool acquired = !occupied.test_and_set();
    Keyboard() = default;
    Keyboard(const Keyboard&) = delete;
    ~Keyboard() {
        if (acquired)
            occupied.clear();
    }
};
} // namespace hap::rt::lib
