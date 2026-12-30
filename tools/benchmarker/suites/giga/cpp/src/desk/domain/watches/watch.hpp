#pragma once
#include "filter.hpp"

namespace desk {
struct Watch {
    int id;
    Filter filter;
    bool matches(const Filter& event) const {
        return filter.accepts(event);
    }
};
} // namespace desk
