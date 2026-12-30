#pragma once

#include "text/utf8.hpp"

namespace hap::rt::lib {
using ::hap::rt::scalar_at;
using ::hap::rt::invalid_utf8;
using ::hap::rt::scalar_count;
inline bool ascii_digit(char x) {
    return x >= '0' && x <= '9';
}
inline bool ascii_letter(char x) {
    return (x >= 'a' && x <= 'z') || (x >= 'A' && x <= 'Z');
}
inline std::string lower_ascii(std::string s) {
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z')
            c = char(c + 32);
    return s;
}
inline int hex_digit(char x) {
    if (ascii_digit(x))
        return x - '0';
    if (x >= 'a' && x <= 'f')
        return x - 'a' + 10;
    if (x >= 'A' && x <= 'F')
        return x - 'A' + 10;
    return -1;
}
} // namespace hap::rt::lib
