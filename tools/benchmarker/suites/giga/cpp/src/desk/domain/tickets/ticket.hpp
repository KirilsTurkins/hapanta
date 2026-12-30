#pragma once

#include "command.hpp"
#include "../identity.hpp"
#include <string>

namespace desk {
struct Ticket {
    int id, owner, agent, priority;
    std::string title, state;
    int revision;
    void change(const User&, Action, int expected);
};

struct Summary {
    int claimed, open, resolved;
};
} // namespace desk
