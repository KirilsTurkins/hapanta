#pragma once

#include "../domain/tickets/ticket.hpp"
#include <string_view>

namespace desk {
enum class Target { session, summary, read, create, change };

struct Route {
    Target target;
    std::string_view method, required;
    int id = 0;
    Action action{};
};

Route route(std::string_view path);
} // namespace desk
