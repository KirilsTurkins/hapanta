#include "array/keys.hpp"

#include <algorithm>
#include <unordered_set>

namespace hap::rt {
namespace {
// Dense, bounded integer domains can be represented in one bit per key.
// Signed offsets are widened before subtraction. Out-of-range queries
// never touch the index, including arbitrary-precision integers.
template <class Read> bool indexed(size_t n, Flags& dst, bool parity, bool invert, Read read) {
    int64_t lo = INT32_MAX, hi = INT32_MIN;
    const auto budget = std::min<size_t>(1u << 24, n * 32 + 64);
    for (size_t i = 0; i < n; ++i) {
        int64_t value;
        if (!read(false, i, value))
            return false;
        lo = std::min(lo, value);
        hi = std::max(hi, value);
        if (static_cast<size_t>(hi - lo) >= budget)
            return false;
    }
    const size_t span = static_cast<size_t>(hi - lo);
    std::vector<uint64_t> bits(1 + span / 64);
    for (size_t i = 0; i < n; ++i) {
        int64_t value = 0;
        read(false, i, value);
        const auto key = static_cast<size_t>(value - lo);
        const auto bit = uint64_t{1} << (key & 63);
        if (parity)
            bits[key >> 6] ^= bit;
        else
            bits[key >> 6] |= bit;
    }
    for (size_t i = 0; i < dst.size(); ++i) {
        int64_t x;
        const auto key = read(true, i, x) ? static_cast<size_t>(x - lo) : unknown;
        const auto found = key <= span && ((bits[key >> 6] >> (key & 63)) & 1) != 0;
        dst[i] = found != invert;
    }
    return true;
}

template <class T, class H = std::hash<T>> struct Index {
    std::unordered_set<T, H> table;
    Index(size_t size) {
        table.reserve(std::min<size_t>(size, 65536));
    }
    void add(T x, bool parity) {
        const auto [it, inserted] = table.insert(x);
        if (parity && !inserted)
            table.erase(it);
    }
};
template <class T> void numeric_floats(const V& x, const V& y, Flags& dst, bool parity, bool invert) {
    const auto& keys = x.get<std::vector<T>>();
    const auto& queries = y.get<std::vector<T>>();
    Index<T> index(keys.size());
    // IEEE numeric equality does not form an equivalence on NaNs.
    // Exclude them on both sides. The hash of either zero is the same.
    for (auto v : keys)
        if (!std::isnan(v))
            index.add(v, parity);
    for (size_t i = 0; i < dst.size(); ++i)
        dst[i] = (!std::isnan(queries[i]) && index.table.contains(queries[i])) != invert;
}
} // namespace

V membership(const V& x, const V& y, bool numeric, bool parity, bool invert) {
    if (x.form || y.form)
        return form(Kind::flag, y.shape);
    const auto n = x.size();
    // Testing a scalar against a short vocabulary takes one sequential
    // pass, and gathering a few queries uses the same contiguous strings.
    // Do not pay for a hash table, buckets and one node per spelling.
    if (x.kind == Kind::text && !parity && (y.scalar() || (n <= 16 && y.size() <= 16))) {
        const auto& words = x.get<Strings>();
        auto member = [&](const std::string& word) {
            return (std::find(words.begin(), words.end(), word) != words.end()) != invert;
        };
        if (y.scalar())
            return flag(member(string(y)));
        Flags answers;
        answers.reserve(y.size());
        for (const auto& word : y.get<Strings>())
            answers.push_back(member(word));
        return stored(Kind::flag, std::move(answers), y.shape);
    }
    Flags dst(y.size(), static_cast<uint8_t>(invert));
    auto finish = [&] { return stored(Kind::flag, std::move(dst), y.shape); };
    if (!n || dst.empty())
        return finish();
    if (x.kind == Kind::i32) {
        const auto& a = x.get<Ints>();
        const auto& b = y.get<Ints>();
        if (indexed(n, dst, parity, invert, [&](bool query, size_t i, int64_t& v) {
                v = (query ? b : a)[i];
                return true;
            }))
            return finish();
    }
    if (x.kind == Kind::integer) {
        const auto& a = x.get<Numbers>();
        const auto& b = y.get<Numbers>();
        if (indexed(n, dst, parity, invert,
                    [&](bool query, size_t i, int64_t& v) { return (query ? b : a)[i].n.small_operand(v); }))
            return finish();
    }
    if (x.kind == Kind::flag) {
        bool values[2]{};
        for (auto v : x.get<Flags>())
            values[v] = !parity || !values[v];
        const auto& input = y.get<Flags>();
        for (size_t i = 0; i < dst.size(); ++i)
            dst[i] = values[input[i]] != invert;
        return finish();
    }
    if (numeric && floating(x.kind)) {
        if (x.kind == Kind::f32)
            numeric_floats<float>(x, y, dst, parity, invert);
        else
            numeric_floats<double>(x, y, dst, parity, invert);
        return finish();
    }
    Index<Key, Hash> index(n);
    for (size_t i = 0; i < n; ++i)
        index.add({&x, i}, parity);
    for (size_t i = 0; i < dst.size(); ++i)
        dst[i] = index.table.contains(Key{&y, i}) != invert;
    return finish();
}
} // namespace hap::rt
