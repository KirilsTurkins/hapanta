#pragma once

#include "array/array.hpp"

#include <unordered_map>

namespace hap::rt {
struct Key {
    P input;
    size_t i;
    bool operator==(const Key&) const;
};
struct Hash {
    size_t operator()(const Key&) const;
};
size_t structural_hash(const V& key);
using Table = std::unordered_map<Key, size_t, Hash>;

struct Groups final : Opaque {
    V keys;
    std::vector<size_t> first;
    std::vector<size_t> id;
    std::vector<size_t> ordinal;
    std::vector<size_t> counts;
    enum class Detail { labels, rows, full };
    explicit Groups(const V&, Detail detail = Detail::full);
    std::vector<std::vector<size_t>> partition() const;
};
std::vector<size_t> permutation(const V& data, bool descending);
std::vector<size_t> permutation_ends(const V& data, bool descending, size_t first, size_t last);
std::vector<size_t> partial_permutation(const V& data, bool descending, P amount);
V membership(const V& keys, const V& queries, bool numeric, bool parity, bool invert);
V group_sum(const V& fn, const Groups&, const V& data, Site);
V aggregate(Math, const V& fn, const V& keys, const Groups* plan, const V& data, Site);
V integers(const std::vector<size_t>& v, const Shape& s);
void vector_keys(const V& x);
void like_keys(const V& x, const V& y);
} // namespace hap::rt
