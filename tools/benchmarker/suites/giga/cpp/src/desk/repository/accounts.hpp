#pragma once

#include "database.hpp"
#include "../domain/identity.hpp"

namespace desk {
struct Accounts {
    Database& db;
    Account find(int id);
};
} // namespace desk
