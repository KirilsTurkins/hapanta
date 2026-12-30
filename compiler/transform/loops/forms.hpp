#pragma once
#include "transform/analysis.hpp"
#include "transform/loops/build.hpp"
#include <bit>

namespace hap::transform::loops::forms {
using Members = std::map<std::string, Node, std::less<>>;
struct Column {
    Type type;
    int length = 0; // 0 scalar, -1 vector, positive fixed extent
    bool operator==(const Column&) const = default;
};
using Schema = std::map<std::string, Column, std::less<>>;

inline Members fields(Node n, unsigned depth = 0) {
    require(depth < 32);
    Members out;
    auto insert = [&](std::string key, Node value) {
        require(!key.empty() && out.size() < 64 && out.emplace(std::move(key), value).second);
    };
    if (n.is("hp_union")) {
        pair(n, "hp_union");
        out = fields(n[0], depth + 1);
        for (auto& [key, v] : fields(n[1], depth + 1))
            insert(key, v);
    } else {
        require(n.is("hp_record"));
        for (auto p = n[0]; p; p = p[0]) {
            require(p.is("hp_with"));
            insert(std::string(p.label()), p[1]);
        }
    }
    require(!out.empty());
    return out;
}
inline std::string member(Node n, Node root) {
    require(n.is("hp_field") && n[0] == root && !n.label().empty());
    return std::string(n.label());
}
template <class M> const auto& get(const M& map, std::string_view key) {
    auto it = map.find(key);
    require(it != map.end());
    return it->second;
}
inline Type type(std::string_view name) {
    if (name == "ℤ")
        return Type::integer;
    if (name == "i32")
        return Type::i32;
    if (name == "i64")
        return Type::i64;
    if (name == "u8")
        return Type::u8;
    if (name == "flag")
        return Type::flag;
    throw Decline{};
}
inline Column shape(Node p) {
    p = p.resolve();
    int width = 0;
    if (p.is("hp_dimension")) {
        require(p.label() == ":");
        width = -1;
        if (p[1]) {
            auto length = p[1].integer();
            require(length && *length >= 1 && *length <= 65536);
            width = int(*length);
        }
        p = p[0].resolve();
    }
    require(p.is("hp_form"));
    return {type(p.op().args[0].text), width};
}
inline Schema schema(Node form) {
    Schema out;
    for (auto& [key, p] : fields(form.resolve()))
        out.emplace(key, shape(p));
    return out;
}
inline Node packed(Node n) {
    require(n.is("hp_field") && n.label() == "packed");
    return pair(n[0], "hp_represent");
}
inline Node packed(Node n, Type target) {
    auto cast = packed(n);
    require(shape(cast[0]) == Column{target, 0});
    return cast[1];
}
inline int64_t number(Node n, Type expected) {
    if (expected == Type::integer) {
        auto x = n.integer();
        require(x.has_value());
        return *x;
    }
    require(n.is("hp_number") && type(n.label()) == expected);
    auto raw = n.op().args[0].bits;
    if (expected == Type::i32)
        return std::bit_cast<int32_t>(uint32_t(raw));
    if (expected == Type::i64)
        return std::bit_cast<int64_t>(raw);
    require(expected == Type::u8);
    return uint8_t(raw);
}
inline std::vector<Node> strand(Node n) {
    require(n.is("hp_stack"));
    std::vector<Node> out;
    for (auto item = n[0]; item; item = item[0]) {
        require(item.is("hp_push") && out.size() < 64);
        out.push_back(item[1]);
    }
    std::ranges::reverse(out);
    require(!out.empty());
    return out;
}
inline std::string text(Node n) {
    require(n.is("hp_text") && !n.op().args[1].bits);
    auto& value = n.op().args[0].text;
    require(value.size() <= 4096 && value.find('\0') == value.npos);
    return value;
}
inline bool singleton(Node n, Type expected, uint64_t value = 0) {
    if (!n.is("hp_array_literal") || type(n.label()) != expected)
        return false;
    auto& data = n.op().args[0].text;
    auto width = expected == Type::i32 ? 4u : expected == Type::u8 ? 1u : 8u;
    if (data.size() != 9 + width || data[0] != 1 || data[1] != 1)
        return false;
    for (unsigned i = 2; i < 9; ++i)
        if (data[i])
            return false;
    uint64_t bits = 0;
    std::memcpy(&bits, data.data() + 9, width);
    return value == bits;
}
} // namespace hap::transform::loops::forms
