#pragma once
#include "standard/data/scope.hpp"

namespace hap::rt::lib::ui {
#ifndef _WIN32
namespace display {
struct Channel;
}
#endif
// Only an accepted input event grants a short, single-use interaction.
// A completion callback and a redraw do not create a new gesture.
struct Interaction {
    std::atomic<bool> used{};
    Monotonic::time_point deadline = Monotonic::now() + std::chrono::seconds(5);
    void* window{};
#ifndef _WIN32
    std::weak_ptr<display::Channel> services;
#endif
};
inline thread_local std::shared_ptr<Interaction> interaction;
struct Gesture {
    std::shared_ptr<Interaction> old = interaction;
    explicit Gesture(std::shared_ptr<Interaction> current) {
        interaction = std::move(current);
    }
    ~Gesture() {
        interaction = std::move(old);
    }
};
inline std::shared_ptr<Interaction> activate(void* window) {
    auto input = std::make_shared<Interaction>();
    input->window = window;
    return input;
}
} // namespace hap::rt::lib::ui
