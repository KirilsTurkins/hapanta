#pragma once
#include <string>

namespace desk {
struct Filter {
    int priority;
    std::string state;
    bool valid() const {
        return priority >= 1 && priority <= 5 &&
               (state == "open" || state == "claimed" || state == "resolved");
    }
    bool accepts(const Filter& event) const {
        return priority <= event.priority && state == event.state;
    }
};
} // namespace desk
