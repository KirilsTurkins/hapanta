#pragma once

#include "../repository/database.hpp"
#include "../repository/events.hpp"
#include "../repository/tickets.hpp"
#include "../domain/tickets/command.hpp"

namespace desk {
class Workflow {
    Database& db;
    Tickets tickets;
    Events events;
    template <class Write> Ticket mutate(const User&, int op, Write);

  public:
    explicit Workflow(Database& connection) : db(connection), tickets{db}, events{db} {}
    Ticket read(const User&, int id);
    Ticket create(const User&, const Create&);
    Ticket change(const User&, int id, Action, Change);
    Summary summary(const User& user) {
        return tickets.summary(user.tenant);
    }
};
} // namespace desk
