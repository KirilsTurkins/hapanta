#pragma once
#include "storage/catalog.hpp"

#include <bit>
#include <cstring>
#include <string_view>

namespace hap::rt::lib::db::local {
// Disk scalars use little endian, text uses UTF-8. Never serialize object
// layouts, process pointers or the host's size_t.
static_assert(std::endian::native == std::endian::little);
struct Output {
    std::string data;
    void append(std::string_view s) {
        check(s.size() <= max_frame - data.size(), "limit");
        data.append(s);
    }
    void byte(uint8_t n) {
        check(data.size() < max_frame, "limit");
        data += static_cast<char>(n);
    }
    void u32(size_t n) {
        check(n <= UINT32_MAX, "limit");
        uint32_t v = static_cast<uint32_t>(n);
        append({reinterpret_cast<const char*>(&v), 4});
    }
    void u64(uint64_t n) {
        append({reinterpret_cast<const char*>(&n), 8});
    }
    void text(std::string_view s) {
        u32(s.size());
        append(s);
    }
    void names(const Strings& fields) {
        u32(fields.size());
        for (auto& f : fields)
            text(f);
    }
    void key(const Key& spec);
    void schema(const Layout& layout);
    void row(const Row& values);
    void edit(const Change& op, uint64_t origin);
};
struct Input {
    std::string_view data;
    size_t pos = 0;
    std::string_view take(size_t n) {
        check(n <= data.size() - pos, "integrityFailed");
        auto result = data.substr(pos, n);
        pos += n;
        return result;
    }
    uint8_t byte() {
        return static_cast<uint8_t>(take(1)[0]);
    }
    bool bit() {
        auto x = byte();
        check(x < 2, "integrityFailed");
        return x != 0;
    }
    uint32_t u32() {
        uint32_t result;
        std::memcpy(&result, take(4).data(), 4);
        return result;
    }
    uint64_t u64() {
        uint64_t result;
        std::memcpy(&result, take(8).data(), 8);
        return result;
    }
    uint32_t count() {
        auto n = u32();
        check(n <= 1024, "integrityFailed");
        return n;
    }
    bool done() const {
        return pos == data.size();
    }
    std::string text() {
        return std::string(take(u32()));
    }
    Strings names();
    Key key();
    Layout schema(const std::string& table);
    Row row();
    Change edit(uint64_t origin);
};
} // namespace hap::rt::lib::db::local
