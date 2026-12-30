#include "sessions.hpp"
#include "../security/credentials.hpp"
#include "../domain/failure.hpp"

namespace desk {
std::string Sessions::login(int id, std::string_view key) {
    const auto account = accounts.find(id);
    if (!matches(loginKey, key, account.proof))
        throw Failure::denied;
    return tokens.issue(account.user);
}
} // namespace desk
