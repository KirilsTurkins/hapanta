#pragma once
#include "array/keys.hpp"
#include "standard/data/library.hpp"
#include "core/columns.hpp"

namespace hap::rt::lib {
struct ValueHash {
    size_t operator()(const V& key) const {
        return structural_hash(key);
    }
};
struct ValueEqual {
    bool operator()(const V& l, const V& r) const {
        return identical(l, r);
    }
};
using Index = std::unordered_map<V, size_t, ValueHash, ValueEqual>;
inline V duplicate(const V& key, size_t first, size_t again) {
    return tag("duplicate", record({{"key", key}, {"first", natural(first)}, {"again", natural(again)}}));
}
inline void key_form(const V& known, const V& item) {
    require(!item.form, "a form is not a key");
    if (known.kind != Kind::any)
        require(identical(known, describe_value(item)), "incompatible key form");
}
} // namespace hap::rt::lib
