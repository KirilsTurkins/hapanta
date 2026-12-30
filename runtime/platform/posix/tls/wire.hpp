#pragma once
#include "standard/network/network.hpp"
#include "standard/security/security.hpp"
#include <hapanta/detail/sha2.hpp>
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hap::rt::lib::net::tls {
using View = std::string_view;
using Input = std::span<const uint8_t>;
inline Input raw(View s) {
    return {reinterpret_cast<const uint8_t*>(s.data()), s.size()};
}
inline std::span<uint8_t> destination(std::string& s) {
    return {reinterpret_cast<uint8_t*>(s.data()), s.size()};
}
inline View view(Input s) {
    return {reinterpret_cast<const char*>(s.data()), s.size()};
}
inline void check(bool valid, const char* why = "tlsProtocol") {
    if (!valid)
        throw Error(why);
}
// Bytes owned by a key, nonce or shared secret are scrubbed on scope exit.
template <size_t N> struct Sensitive {
    std::array<uint8_t, N> data{};
    ~Sensitive() {
        digest_impl::erase(data.data(), N);
    }
};
inline std::string random_string(size_t n) {
    std::string s(n, 0);
    check(random_bytes(destination(s)), "unavailable");
    return s;
}
inline std::string byte(unsigned n) {
    check(n <= 255);
    return std::string(1, static_cast<char>(n));
}
inline std::string number(size_t n, size_t width) {
    check(width > 0 && width <= 4 && n < (uint64_t{1} << (8 * width)), "tlsLimit");
    std::string out(width, 0);
    for (size_t i = width; i > 0; --i) {
        out[i - 1] = static_cast<char>(n);
        n >>= 8;
    }
    return out;
}
inline std::string u16(size_t n) {
    return number(n, 2);
}
inline std::string vector_of(View body, size_t width = 2) {
    auto out = number(body.size(), width);
    out += body;
    return out;
}
inline std::string message(unsigned type, View body) {
    return byte(type) + vector_of(body, 3);
}
inline std::string extension(unsigned type, View body) {
    return u16(type) + vector_of(body);
}

// Non-owning cursor. Every nested length is bounded by the parent's
// remaining bytes and the caller must consume the complete structure.
struct Cursor {
    View data;
    bool empty() const {
        return data.empty();
    }
    void end() const {
        check(empty());
    }
    View take(size_t n) {
        check(n <= data.size());
        auto part = data.substr(0, n);
        data.remove_prefix(n);
        return part;
    }
    unsigned get() {
        check(!empty());
        auto value = static_cast<uint8_t>(data.front());
        data.remove_prefix(1);
        return value;
    }
    unsigned read(size_t width = 2) {
        check(width && width <= 4);
        unsigned value = 0;
        for (auto c : take(width))
            value = (value << 8) | static_cast<uint8_t>(c);
        return value;
    }
    View vector(size_t width = 2) {
        return take(read(width));
    }
};
inline View vector_body(View data, size_t width = 2) {
    Cursor cursor{data};
    auto body = cursor.vector(width);
    cursor.end();
    return body;
}
inline bool offered(View list, unsigned requested) {
    check(!list.empty() && list.size() % 2 == 0);
    Cursor c{list};
    while (!c.empty())
        if (c.read() == requested)
            return true;
    return false;
}
using Hash = digest_impl::Digest<digest_impl::Sha2<256>>;
using Key = Sensitive<32>;
inline Hash::Output hash(View input) {
    Hash h;
    h.update(raw(input));
    return h.finish();
}
inline Hash::Output snapshot(const Hash& transcript) {
    auto h = transcript;
    return h.finish();
}
inline std::string lower(View name) {
    std::string result(name);
    for (auto& c : result)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    return result;
}
} // namespace hap::rt::lib::net::tls
