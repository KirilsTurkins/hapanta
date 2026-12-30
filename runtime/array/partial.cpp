#include "array/keys.hpp"
#include "array/radix.hpp"
#include "core/work.hpp"

#include <algorithm>
#include <array>
#include <numeric>

namespace hap::rt {
namespace {
using Order = std::vector<size_t>;

// Keep the worst retained index at the root. When taking from the back,
// reverse the whole order including ties, then reverse the survivors.
template <class Before> void keep(size_t* heap, size_t count, size_t start, size_t end, Before before) {
    if (count == 1) {
        size_t selected = start;
        for (auto i = start + 1; i < end; ++i)
            if (before(i, selected))
                selected = i;
        *heap = selected;
        return;
    }
    std::iota(heap, heap + count, start);
    std::make_heap(heap, heap + count, before);
    for (auto i = start + count; i < end; ++i)
        if (before(i, *heap)) {
            std::pop_heap(heap, heap + count, before);
            heap[count - 1] = i;
            std::push_heap(heap, heap + count, before);
        }
}

template <class Before> Order best(size_t n, size_t count, bool tail, Before before) {
    Order kept(count);
    keep(kept.data(), count, 0, n, before);
    std::sort_heap(kept.begin(), kept.end(), before);
    if (tail)
        std::reverse(kept.begin(), kept.end());
    return kept;
}

// Each independently selected local top k is a superset of that block's
// global winners. Merge using original indices so ties span partitions.
template <class Before> Order local_best(size_t n, size_t count, bool tail, Before before) {
    constexpr size_t grain = 131072;
    const auto parts = n < grain * 2 ? 1 : std::min<size_t>(n / grain, work::capacity());
    if (parts == 1)
        return best(n, count, tail, before);
    const auto width = (n + parts - 1) / parts;
    Order all(parts * count);
    auto* out = all.data();
    work::split(parts, 1, 1, [&](size_t base, size_t length) noexcept -> uint64_t {
        for (size_t i = base; i < base + length; ++i)
            keep(out + i * count, count, i * width, std::min(n, (i + 1) * width), before);
        return 0;
    });
    std::partial_sort(out, out + count, out + all.size(), before);
    all.resize(count);
    if (tail)
        std::reverse(all.begin(), all.end());
    return all;
}

// For a compact key interval one histogram gives the absolute start
// of every tie group. A single stable scatter then handles both ends.
template <class Read, class U> Order scatter_ends(size_t n, size_t first, size_t last, Read read, U lo) {
    std::array<size_t, 256> starts{};
    for (size_t i = 0; i < n; ++i)
        ++starts[read(i) - lo];
    size_t cursor = 0;
    for (auto& start : starts) {
        const auto length = start;
        start = cursor;
        cursor += length;
    }
    Order out(first + last);
    const auto offset = n - last;
    for (size_t i = 0; i < n; ++i) {
        const auto pos = starts[read(i) - lo]++;
        if (pos < first)
            out[pos] = i;
        else if (pos >= offset)
            out[first + (pos - offset)] = i;
    }
    return out;
}

// Find the byte containing rank k, narrowing only that bucket. Stop when
// the earlier buckets and the cutoff bucket together fit in 1.5 k slots.
// A large tie on the last digit is truncated in original source order.
template <class Read> Order select_bucket(size_t n, size_t count, bool tail, Read read) {
    using U = decltype(read(0));
    const auto mask = tail ? ~U{} : U{};
    U lo = read(0) ^ mask, hi = lo;
    for (size_t i = 1; i < n; ++i) {
        const auto key = read(i) ^ mask;
        lo = std::min(lo, key);
        hi = std::max(hi, key);
    }
    const auto rank = [&](size_t i) { return (read(i) ^ mask) - lo; };
    U prefix = 0, last = hi - lo;
    if (last <= 255) {
        // With a small interval every bucket is already one exact value.
        // Assign global ranks in a single stable pass and keep the slice.
        const U first = tail ? ~hi : lo;
        return scatter_ends(n, tail ? 0 : count, tail ? count : 0, read, first);
    }
    size_t need = count, skip = 0;
    for (;;) {
        const unsigned width = static_cast<unsigned>(std::bit_width(last - prefix));
        const auto shift = width > 8 ? width - 8 : 0;
        std::array<size_t, 256> histogram{};
        for (size_t i = 0; i < n; ++i) {
            const auto key = rank(i);
            if (key >= prefix && key <= last)
                ++histogram[(key - prefix) >> shift];
        }
        size_t digit = 0;
        while (need > histogram[digit])
            need -= histogram[digit++];
        prefix += static_cast<U>(digit) << shift;
        last = prefix + ((U{1} << shift) - 1);
        if (!shift) {
            if (tail)
                skip = histogram[digit] - need;
            break;
        }
        if (histogram[digit] - need <= count / 2)
            break;
    }
    Order positions;
    std::vector<U> keys;
    positions.reserve(count + count / 2);
    keys.reserve(count + count / 2);
    for (size_t i = 0; i < n; ++i) {
        const auto key = read(i);
        const auto x = (key ^ mask) - lo;
        if (x > last)
            continue;
        if (prefix == last && x == last) {
            if (skip) {
                --skip;
                continue;
            }
            if (!need)
                continue;
            --need;
        }
        positions.push_back(i);
        keys.push_back(key);
    }
    const auto order = radix::order(keys);
    const auto offset = tail ? order.size() - count : 0;
    Order selected(count);
    for (size_t i = 0; i < count; ++i)
        selected[i] = positions[order[offset + i]];
    return selected;
}

template <class T> Order typed(const std::vector<T>& data, bool descending, size_t count, bool tail) {
    const auto n = data.size();
    const auto read = [&](size_t i) { return radix::key(data[i], descending); };
    Order result;
    if (radix::monotone(n, count, tail, read, result))
        return result;
    if (count > 512 && n >= 4096)
        return select_bucket(n, count, tail, read);
    return local_best(n, count, tail, [&](size_t i, size_t j) {
        const auto a = read(i), b = read(j);
        if (a == b)
            return tail ? i > j : i < j;
        return tail ? a > b : a < b;
    });
}

template <class T> Order ends(const std::vector<T>& data, bool descending, size_t first, size_t last) {
    if (!first && !last)
        return {};
    if (!last)
        return typed(data, descending, first, false);
    if (!first)
        return typed(data, descending, last, true);
    const auto read = [&](size_t i) { return radix::key(data[i], descending); };
    auto lo = read(0), hi = lo;
    for (size_t j = 1; j < data.size() && hi - lo <= 255; ++j) {
        const auto key = read(j);
        lo = std::min(lo, key);
        hi = std::max(hi, key);
    }
    if (hi - lo <= 255)
        return scatter_ends(data.size(), first, last, read, lo);
    auto result = typed(data, descending, first, false);
    auto suffix = typed(data, descending, last, true);
    result.insert(result.end(), suffix.begin(), suffix.end());
    return result;
}
} // namespace

Order permutation_ends(const V& data, bool descending, size_t first, size_t last) {
    if (first > data.size() / 3 || last > data.size() / 3 - first)
        return permutation(data, descending);
    switch (data.kind) {
    case Kind::f32:
        return ends(data.get<Singles>(), descending, first, last);
    case Kind::f64:
        return ends(data.get<Doubles>(), descending, first, last);
    case Kind::i32:
        return ends(data.get<Ints>(), descending, first, last);
    case Kind::flag:
        return ends(data.get<Flags>(), descending, first, last);
    default:
        return permutation(data, descending);
    }
}

// Called only for a valid concrete grade. The original take still checks
// the count at its own site. When it cannot be used as a scheduling hint,
// finish grading and gathering first, preserving any earlier diagnostic.
Order partial_permutation(const V& data, bool descending, P amount) {
    if (!amount || !amount->scalar() || amount->form || amount->kind != Kind::integer)
        return permutation(data, descending);
    int64_t request;
    try {
        request = index(*amount);
    } catch (const std::overflow_error&) {
        return permutation(data, descending);
    }
    const bool tail = request < 0;
    const auto count = tail ? size_t{0} - size_t(request) : size_t(request);
    if (!count)
        return {};
    if (count > data.size())
        return permutation(data, descending);
    const auto numeric =
        data.kind == Kind::i32 || data.kind == Kind::f32 || data.kind == Kind::f64 || data.kind == Kind::flag;
    const auto bounded =
        numeric ? count <= data.size() / 3 : count <= 4096 && (count <= 16 || count <= data.size() / 16);
    if (!bounded) {
        auto order = permutation(data, descending);
        if (tail)
            order.erase(order.begin(), order.end() - static_cast<ptrdiff_t>(count));
        else
            order.resize(count);
        return order;
    }
    switch (data.kind) {
    case Kind::f32:
        return typed(data.get<Singles>(), descending, count, tail);
    case Kind::f64:
        return typed(data.get<Doubles>(), descending, count, tail);
    case Kind::i32:
        return typed(data.get<Ints>(), descending, count, tail);
    case Kind::flag:
        return typed(data.get<Flags>(), descending, count, tail);
    default:
        return best(data.size(), count, tail, [&](size_t i, size_t j) {
            const auto c = compare_at(data, i, data, j);
            if (c == 0)
                return tail ? i > j : i < j;
            return descending != tail ? c > 0 : c < 0;
        });
    }
}
} // namespace hap::rt
