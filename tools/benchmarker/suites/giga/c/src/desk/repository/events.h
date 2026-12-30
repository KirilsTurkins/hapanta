#pragma once
#include "../domain/tickets/ticket.h"

DeskError record_event(User user, int op, const Ticket* t);
