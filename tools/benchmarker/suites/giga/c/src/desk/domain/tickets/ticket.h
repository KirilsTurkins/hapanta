#pragma once
#include "../failure.h"
#include "../identity.h"

#include "command.h"

typedef struct {
    int id, owner, agent, priority, revision;
    char title[61], state[9];
} Ticket;

Ticket open_ticket(User user, const Command* cmd);
DeskError transition(Ticket* t, User user, const Command* cmd);
