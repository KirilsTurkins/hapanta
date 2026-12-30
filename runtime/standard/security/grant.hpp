#pragma once
#include "standard/data/library.hpp"

namespace hap::rt::lib {
#define HAP_GRANT(n)                                                                                         \
    static V grant_##n(const std::string&);                                                                  \
    HAP_ENTRY P hp_grant_##n(P, P, const char* data, Site where) {                                          \
        return result(where, [&] { return grant_##n(data ? data : ""); });                                   \
    }                                                                                                        \
    static V grant_##n([[maybe_unused]] const std::string& value)

inline void bare(const std::string& value) {
    require(value.empty(), "unexpected option on capability grant");
}
} // namespace hap::rt::lib
