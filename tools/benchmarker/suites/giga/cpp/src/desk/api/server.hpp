#pragma once
#include <cstddef>

namespace desk {
class TicketController;
class Tokens;
int serve(TicketController& tickets, const Tokens& tokens, std::size_t watchLimit);
} // namespace desk
