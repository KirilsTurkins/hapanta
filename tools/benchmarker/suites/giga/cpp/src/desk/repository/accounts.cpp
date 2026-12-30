#include "accounts.hpp"

namespace desk {
Account Accounts::find(int id) {
    auto a = db.execute("SELECT tenant,kind,proof FROM accounts WHERE id=?", id);
    if (a[0] == "NONE")
        throw Failure::denied;
    if (a.size() != 4 || a[0] != "ROW")
        throw Failure::storage;
    return {{id, number(a[1]), a[2]}, a[3]};
}
} // namespace desk
