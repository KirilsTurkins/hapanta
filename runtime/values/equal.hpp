#pragma once

#include <cstdint>
#include <cstring>
#include <string_view>

namespace hap::rt::transient {
// Keys and short spans need at most two overlapping loads from each
// input. Both loads stay inside the view, even at a page boundary.
template <class T> inline bool equal_ends(std::string_view a, std::string_view b) {
    auto load = [](const char* p) {
        T x;
        std::memcpy(&x, p, sizeof(T));
        return x;
    };
    auto offset = a.size() - sizeof(T);
    return load(a.data()) == load(b.data()) && load(a.data() + offset) == load(b.data() + offset);
}
inline bool equal_bytes(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    if (a.data() == b.data())
        return true;
    if (a.size() > 16)
        return a == b;
    if (a.size() >= 8)
        return equal_ends<uint64_t>(a, b);
    if (a.size() >= 4)
        return equal_ends<uint32_t>(a, b);
    if (a.size() >= 2)
        return equal_ends<uint16_t>(a, b);
    return a.empty() || a.front() == b.front();
}
} // namespace hap::rt::transient
