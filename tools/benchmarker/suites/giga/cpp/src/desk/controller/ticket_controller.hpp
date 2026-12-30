#pragma once

#include "request.hpp"
#include "response.hpp"
#include "../security/tokens.hpp"
#include "../service/sessions.hpp"
#include "../service/workflow.hpp"

namespace desk {
class TicketController {
    const Tokens& tokens;
    Sessions& sessions;
    Workflow& tickets;

  public:
    TicketController(const Tokens& verifier, Sessions& login, Workflow& workflow)
        : tokens(verifier), sessions(login), tickets(workflow) {}
    Response handle(const Request&);
};
} // namespace desk
