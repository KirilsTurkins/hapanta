#pragma once
#include "request.hpp"
#include "response.hpp"
#include "../security/tokens.hpp"
#include "../service/subscriptions.hpp"

namespace desk {
class WatchController {
    const Tokens& tokens;
    Subscriptions watches;

  public:
    WatchController(const Tokens& verifier, std::size_t limit) : tokens(verifier), watches(limit) {}
    Response handle(const Request&);
};
} // namespace desk
