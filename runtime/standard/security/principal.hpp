#pragma once
#include "core/value.hpp"

namespace hap::rt {
struct Principal final : Opaque {
    Cells permissions;
    std::string subject, tenant, sid;
    bool signed_in = false;
    bool fixture = false;
};
inline bool permitted(const Principal& user, const V& grant) {
    for (auto& permission : user.permissions)
        if (identical(permission, grant))
            return true;
    return false;
}
} // namespace hap::rt
