#include "array/array.hpp"
#include "core/loops.hpp"

#include <bit>
#include <limits>
#include <type_traits>

namespace hap::rt {
namespace {
// Store each candidate once. Candidates expire in insertion order, and a
// new extremum discards every older candidate it dominates. No per-element
// allocations, including on platforms with very small deque blocks.
template <class Item> class Candidates {
    std::vector<Item> ring;
    size_t first = 0, end = 0, used = 0;
    size_t next(size_t p) const {
        return p + 1 == ring.size() ? 0 : p + 1;
    }

  public:
    explicit Candidates(size_t width) : ring(width) {}
    template <class Dominates> const Item& push(size_t i, Item value, Dominates dominates) {
        if (used && i - ring[first].index >= ring.size()) {
            first = next(first);
            --used;
        }
        while (used) {
            const auto back = end ? end - 1 : ring.size() - 1;
            if (!dominates(value, ring[back]))
                break;
            end = back;
            --used;
        }
        ring[end] = value;
        end = next(end);
        ++used;
        return ring[first];
    }
};

template <class T, bool minimum> V extrema(const V& b, size_t width, size_t count) {
    const auto& x = b.get<std::vector<T>>();
    std::vector<T> output(count);
    struct Position {
        size_t index;
    };
    Candidates<Position> queue(width);
    auto dominates = [&](Position a, Position z) {
        const auto& u = x[a.index];
        const auto& v = x[z.index];
        if constexpr (std::is_floating_point_v<T>) {
            if (std::isnan(u))
                return true;
            if (std::isnan(v))
                return false;
            if (u == 0 && v == 0)
                return minimum ? std::signbit(u) : !std::signbit(u);
        }
        return minimum ? u <= v : u >= v;
    };
    for (size_t i = 0; i < x.size(); ++i) {
        const auto best = queue.push(i, {i}, dominates).index;
        if (i + 1 < width)
            continue;
        if constexpr (std::is_floating_point_v<T>) {
            output[i + 1 - width] = std::isnan(x[best]) ? std::numeric_limits<T>::quiet_NaN() : x[best];
        } else
            output[i + 1 - width] = x[best];
    }
    return stored(b.kind, std::move(output), vector_shape(count));
}

template <class T> V extrema(Math op, const V& b, size_t width, size_t n) {
    return op == Math::min ? extrema<T, true>(b, width, n) : extrema<T, false>(b, width, n);
}

V logical(Math op, const V& b, size_t width, size_t n) {
    const auto& x = b.get<Flags>();
    Flags output(n);
    size_t ones = 0;
    for (size_t i = 0; i < x.size(); ++i) {
        ones += x[i];
        if (i >= width)
            ones -= x[i - width];
        if (i + 1 >= width)
            output[i + 1 - width] = static_cast<uint8_t>(op == Math::land  ? ones == width
                                                         : op == Math::lor ? ones != 0
                                                                           : (ones & 1) != 0);
    }
    return stored(Kind::flag, std::move(output), vector_shape(n));
}

// Enter this path only when the cheap absolute bound is inconclusive.
// For each window, all ordered prefixes must fit, including a prefix
// canceled by a later term. The extrema of the absolute prefix sequence
// give the exact range relative to the prefix before this window.
//
// Prefix counters are modulo 2^64. Their *differences* are small. After a
// valid window, sliding it removes one i32 and appends one i32. Therefore
// every candidate differs from the base by at most 3 * 2^31. Check each
// prefix of the first window immediately to establish the same invariant.
size_t checked_suffix(const Ints& x, Ints& output, size_t width, size_t start) {
    struct Prefix {
        size_t index;
        uint64_t value;
    };
    Candidates<Prefix> low(width), high(width);
    auto difference = [](uint64_t a, uint64_t b) { return std::bit_cast<int64_t>(a - b); };
    auto less = [&](Prefix a, Prefix b) { return difference(a.value, b.value) <= 0; };
    auto more = [&](Prefix a, Prefix b) { return difference(a.value, b.value) >= 0; };
    uint64_t prefix = 0, base = 0;
    for (size_t i = start; i < x.size(); ++i) {
        prefix += static_cast<uint64_t>(x[i]);
        const auto lo = low.push(i, {i, prefix}, less).value;
        const auto hi = high.push(i, {i, prefix}, more).value;
        if (difference(lo, base) < INT32_MIN || difference(hi, base) > INT32_MAX)
            return i + 1 - start < width ? start : i + 1 - width;
        if (i + 1 - start >= width) {
            output[i + 1 - width] = static_cast<int32_t>(difference(prefix, base));
            base += static_cast<uint64_t>(x[i + 1 - width]);
        }
    }
    return unknown;
}

size_t checked_sums(const Ints& x, Ints& output, size_t width) {
    if (width > UINT32_MAX)
        return checked_suffix(x, output, width, 0);
    int64_t total = 0, bound = 0;
    for (size_t i = 0; i < x.size(); ++i) {
        if (i >= width) {
            total -= x[i - width];
            bound -= std::abs(int64_t(x[i - width]));
        }
        total += x[i];
        bound += std::abs(int64_t(x[i]));
        if (i + 1 < width)
            continue;
        if (bound > INT32_MAX)
            return checked_suffix(x, output, width, i + 1 - width);
        output[i + 1 - width] = static_cast<int32_t>(total);
    }
    return unknown;
}

V exact_sums(const V& b, size_t width, size_t n) {
    const auto& x = b.get<Numbers>();
    Numbers dst(n);
    auto total = x.front();
    for (size_t j = 1; j < width; ++j)
        total = total + x[j];
    dst[0] = total;
    for (size_t i = 1; i < n; ++i) {
        total = (total - x[i - 1]) + x[i - 1 + width];
        dst[i] = total;
    }
    return stored(b.kind, std::move(dst), vector_shape(n));
}

template <class T> using Slide = void (HAPANTA_CALL *)(const T*, const T*, T*, const size_t*);

template <class T> V floating_sums(const V& b, size_t width, size_t n, Slide<T> slide) {
    const auto* src = b.get<std::vector<T>>().data();
    std::vector<T> dst(n);
    if (slide) {
        // Each worker reads its own right halo and writes only its interval.
        const auto grain = std::max<size_t>(256, 1 + ((1u << 21) - 1) / width);
        work::split(n, grain, 64 / sizeof(T),
                    [=, out = dst.data()](size_t i, size_t len) noexcept -> uint64_t {
                        const size_t shape[]{width, len};
                        slide(nullptr, src + i, out + i, shape);
                        return 0;
                    });
    } else {
        for (size_t i = 0; i < n; ++i) {
            T total = src[i];
            for (size_t j = 1; j < width; ++j)
                total += src[i + j];
            dst[i] = total;
        }
    }
    return stored(b.kind, std::move(dst), vector_shape(n));
}

template <class T, Kind K> P generated(size_t width, P b, PartitionMap fixed, Slide<T> slide, Site site) {
    return result(site, [&] {
        if (b->kind != K)
            throw std::logic_error("inconsistent window input");
        const auto n = window_count(*b, width);
        if (b->form)
            return form(K, vector_shape(n));
        if (!n)
            return allocate(form(K), vector_shape(0));
        if (width == 1)
            return *b;
        if (slide)
            return floating_sums<T>(*b, width, n, slide);
        std::vector<T> dst(n);
        loops::map(fixed, static_cast<const T*>(nullptr), b->get<std::vector<T>>().data(), dst.data(), n,
                   width - 1);
        return stored(K, std::move(dst), vector_shape(n));
    });
}
} // namespace

V sliding(Math op, const V& b, size_t width, Site site, P fallback) {
    const auto n = window_count(b, width);
    auto generic = [&] {
        if (!fallback)
            throw std::logic_error("missing window function");
        return window(*fallback, b, width, site);
    };
    const bool flags = op == Math::land || op == Math::lor || op == Math::lxor;
    if (flags ? b.kind != Kind::flag : (!exact(b.kind) && b.kind != Kind::i32 && !floating(b.kind)))
        return generic();
    if (b.form)
        return form(b.kind, vector_shape(n));
    if (!n)
        return allocate(form(b.kind), vector_shape(0));
    if (width == 1)
        return b;
    if (flags)
        return logical(op, b, width, n);
    if (op == Math::min || op == Math::max) {
        if (b.kind == Kind::i32)
            return extrema<int32_t>(op, b, width, n);
        if (b.kind == Kind::f32)
            return extrema<float>(op, b, width, n);
        if (b.kind == Kind::f64)
            return extrema<double>(op, b, width, n);
        return extrema<Exact>(op, b, width, n);
    }
    if (op != Math::add)
        return generic();
    if (b.kind == Kind::f32)
        return floating_sums<float>(b, width, n, nullptr);
    if (b.kind == Kind::f64)
        return floating_sums<double>(b, width, n, nullptr);
    if (exact(b.kind))
        return exact_sums(b, width, n);
    Ints dst(n);
    const auto first = checked_sums(b.get<Ints>(), dst, width);
    if (first != unknown) {
        // Replay only the first failing window, in the original closure,
        // to retain its source location, logical index and element.
        Scope scope;
        if (arena.current_index == unknown)
            arena.current_index = first;
        auto item = slice(b, 0, first, first + width);
        if (fallback)
            (void)invoke(*fallback, nullptr, &item, site);
        else
            (void)reduce(Reduction::fold, Math::add, nullptr, item, "", site);
        throw std::logic_error("inconsistent checked window");
    }
    return stored(Kind::i32, std::move(dst), vector_shape(n));
}

#define FOLD(name, op)                                                                                       \
    HAP_ENTRY P hp_window_##name(P f, P b, P width, Site site) {                                            \
        return result(site, [&] { return sliding(Math::op, *b, count(*width), site, f); });                  \
    }
FOLD(add, add)
FOLD(min, min)
FOLD(max, max)
FOLD(and, land)
FOLD(or, lor)
FOLD(xor, lxor)
#undef FOLD

#define GENERATED(type, kind)                                                                                \
    HAP_ENTRY P hp_sliding_sum_##kind(P width, P b, Slide<type> code, Site site) {                          \
        return generated<type, Kind::kind>(at(site, [&] { return count(*width); }), b, nullptr, code, site); \
    }                                                                                                        \
    HAP_ENTRY P hp_fixed_window_##kind(size_t width, P b, PartitionMap code, Site site) {                   \
        return generated<type, Kind::kind>(width, b, code, nullptr, site);                                   \
    }
GENERATED(float, f32)
GENERATED(double, f64)
#undef GENERATED
} // namespace hap::rt
