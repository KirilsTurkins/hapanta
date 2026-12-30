#pragma once
#include "../domain/tickets/ticket.h"

DeskError read_ticket(User user, int id, Ticket* out);
DeskError mutate(User user, const Command* command, Ticket* out);
DeskError summary(User user, int counts[3]);
