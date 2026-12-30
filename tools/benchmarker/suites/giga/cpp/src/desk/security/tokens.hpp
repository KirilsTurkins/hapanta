#pragma once

#include "../domain/identity.hpp"
#include <string>
#include <string_view>

namespace desk {
class Tokens {
    std::string signing;

  public:
    explicit Tokens(std::string_view key) : signing(key) {}
    std::string issue(const User& user) const;
    User verify(std::string_view authorization) const;
};
} // namespace desk
