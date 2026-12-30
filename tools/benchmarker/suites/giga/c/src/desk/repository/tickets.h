#pragma once
#include "../domain/tickets/ticket.h"

DeskError load_ticket(int tenant, int id, Ticket* out);
DeskError insert_ticket(int tenant, const Ticket* t);
DeskError update_ticket(int tenant, const Ticket* t);
DeskError count_tickets(int tenant, int counts[3]);
