#pragma once

#include "database.hpp"
#include "../domain/tickets/ticket.hpp"

namespace desk {
struct Tickets {
    Database& db;
    Ticket find(int tenant, int id);
    void insert(int tenant, const Ticket&);
    void update(int tenant, const Ticket&);
    Summary summary(int tenant);
};
} // namespace desk
