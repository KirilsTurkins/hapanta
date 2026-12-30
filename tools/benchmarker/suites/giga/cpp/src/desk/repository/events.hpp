#pragma once

#include "database.hpp"
#include "../domain/tickets/ticket.hpp"

namespace desk {
struct Events {
    Database& db;
    void append(const User& user, int op, const Ticket& ticket);
};
} // namespace desk
