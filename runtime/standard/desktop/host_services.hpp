#pragma once
#include "standard/desktop/interaction.hpp"
#include <deque>
#include <future>
#include <mutex>
#include <thread>

namespace hap::rt::lib::ui::display {
// Desktop jobs can run on a worker. Only the owning display thread
// touches AppKit or the X connection. Keep arena values on the caller.
struct Request {
    enum Type { open, save, read, write } type;
    std::string title, value;
    size_t limit = 0;
};
struct Answer {
    std::string tag = "unavailable", value;
};
struct Endpoint {
    virtual ~Endpoint() = default;
    virtual Answer perform(const Request&) = 0;
};
struct Channel {
    using Call = std::packaged_task<Answer(Endpoint&)>;
    const std::thread::id thread = std::this_thread::get_id();
    std::mutex guard;
    std::deque<Call> pending;
    Endpoint* owner;
    explicit Channel(Endpoint& display) : owner(&display) {}
    void close() {
        std::lock_guard lock(guard);
        owner = nullptr;
        pending.clear();
    }
    void pump() {
        std::deque<Call> calls;
        {
            std::lock_guard lock(guard);
            calls.swap(pending);
        }
        for (auto& task : calls)
            task(*owner);
    }
    Answer ask(Request request) {
        if (thread == std::this_thread::get_id())
            return owner ? owner->perform(request) : Answer{};
        auto stop = context.stop;
        auto deadline = interaction->deadline;
        Call task([request = std::move(request), stop, deadline](Endpoint& display) {
            if (stop.stop_requested() || Monotonic::now() >= deadline)
                return Answer{"denied", {}};
            return display.perform(request);
        });
        auto result = task.get_future();
        {
            std::lock_guard lock(guard);
            if (!owner)
                return {};
            pending.push_back(std::move(task));
        }
        while (result.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout)
            context.poll();
        try {
            return result.get();
        } catch (const std::future_error&) {
            return {};
        }
    }
};
} // namespace hap::rt::lib::ui::display
