#pragma once
#include <cstdint>
#include <string>

namespace hap::ir {
// A projection from a formal argument. No storage or offsets from a
// compiler process are copied into an application object.
struct Input {
    unsigned base = 0;
    std::string field;

    bool valid() const {
        return (base == 2 || base == 3) && field.find('\0') == field.npos;
    }
    std::string encode() const {
        return char(base) + field + '\0';
    }
    bool operator==(const Input&) const = default;
};
} // namespace hap::ir
