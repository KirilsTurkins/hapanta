#pragma once

#include <string>

namespace desk {
struct User {
    int id, tenant;
    std::string role;
};
struct Account {
    User user;
    std::string proof;
};
} // namespace desk
