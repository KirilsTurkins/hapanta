#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace hap::rt::lib::ip {
using V4 = std::array<uint8_t, 4>;
using V6 = std::array<uint8_t, 16>;

inline std::optional<V4> ipv4(std::string_view input) {
    V4 bytes{};
    for (size_t i = 0; i != 4; ++i) {
        auto sep = input.find('.');
        if ((i == 3) != (sep == input.npos))
            return {};
        auto part = input.substr(0, sep);
        if (part.empty() || part.size() > 3 || (part.size() > 1 && part.front() == '0'))
            return {};
        unsigned value = 0;
        for (char c : part) {
            if (c < '0' || c > '9')
                return {};
            value = value * 10 + unsigned(c - '0');
        }
        if (value > 255)
            return {};
        bytes[i] = static_cast<uint8_t>(value);
        if (i != 3)
            input.remove_prefix(sep + 1);
    }
    return bytes;
}

// Parse both halves once. A double colon always replaces at least one
// group. A final dotted quad occupies two groups, even after compression.
inline std::optional<V6> ipv6(std::string_view input) {
    if (input.size() < 2 || input.size() > 45)
        return {};
    V6 bytes{};
    size_t used = 0;
    auto groups = [&](std::string_view parts, bool tail) {
        if (parts.empty())
            return true;
        for (;;) {
            auto sep = parts.find(':');
            auto part = parts.substr(0, sep);
            if (part.empty() || used == 16)
                return false;
            if (tail && sep == parts.npos && part.find('.') != part.npos) {
                auto dotted = ipv4(part);
                if (!dotted || used > 12)
                    return false;
                for (auto byte : *dotted)
                    bytes[used++] = byte;
                return true;
            }
            if (part.size() > 4)
                return false;
            unsigned word = 0;
            for (char c : part) {
                word <<= 4;
                if ('0' <= c && c <= '9')
                    word += unsigned(c - '0');
                else if ('A' <= c && c <= 'F')
                    word += unsigned(c - 'A' + 10);
                else if ('a' <= c && c <= 'f')
                    word += unsigned(c - 'a' + 10);
                else
                    return false;
            }
            bytes[used++] = static_cast<uint8_t>(word >> 8);
            bytes[used++] = static_cast<uint8_t>(word & 255);
            if (sep == parts.npos)
                return true;
            parts.remove_prefix(sep + 1);
        }
    };
    auto gap = input.find("::");
    if (gap == input.npos) {
        if (!groups(input, true) || used != 16)
            return {};
    } else {
        if (!groups(input.substr(0, gap), false))
            return {};
        const auto start = used;
        if (!groups(input.substr(gap + 2), true) || used >= 16)
            return {};
        auto end = std::move_backward(bytes.begin() + start, bytes.begin() + used, bytes.end());
        std::fill(bytes.begin() + start, end, uint8_t{0});
    }
    return bytes;
}
} // namespace hap::rt::lib::ip
