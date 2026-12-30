#pragma once

#include "../repository/accounts.hpp"
#include "../security/tokens.hpp"
#include <string>
#include <string_view>

namespace desk {
class Sessions {
    Accounts accounts;
    std::string loginKey;
    const Tokens& tokens;

  public:
    Sessions(Database& db, std::string_view key, const Tokens& issuer)
        : accounts{db}, loginKey(key), tokens(issuer) {}
    std::string login(int id, std::string_view key);
};
} // namespace desk
