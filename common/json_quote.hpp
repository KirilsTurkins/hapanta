#pragma once

#include <ostream>
#include <string_view>

namespace hap {
inline void quote_json(std::ostream& out, std::string_view text) {
    constexpr std::string_view hex = "0123456789abcdef";
    out.put('"');
    for (unsigned char c : text) {
        if (c == '"' || c == '\\')
            out.put('\\').put(char(c));
        else if (c < 32)
            out << "\\u00" << hex[c >> 4] << hex[c & 15];
        else
            out.put(char(c));
    }
    out.put('"');
}
} // namespace hap
