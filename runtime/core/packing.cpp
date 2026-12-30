#include "core/packing.hpp"
#include "common/result_tags.hpp"
#include "core/algorithm.hpp"
#include "core/fixed.hpp"
#include "core/slice.hpp"
#include "core/word_output.hpp"

#include <bit>
#include <cmath>
#include <limits>

namespace hap::rt {
// A signed value fits in i32 exactly when its unsigned zigzag code
// fits in 32 bits. Bit zero also records whether any input is negative.
// This combines the mandatory narrowing check with the conversion,
// without a separate pass over either column.
template <class U> bool Storage::narrow_i32(std::span<const U> input) {
    static_assert(std::is_integral_v<U> && std::numeric_limits<U>::digits > 31);
    auto& cells = std::get<Ints>(edit());
    if (cells.size() != input.size())
        throw std::logic_error("inconsistent narrowing destination");
    uint64_t bits = 0;
    for (size_t i = 0; i < input.size(); ++i) {
        const auto v = uint64_t(input[i]);
        if constexpr (std::is_signed_v<U>)
            bits |= (v << 1) ^ (uint64_t{0} - (v >> 63));
        else
            bits |= v;
        cells[i] = int32_t(v);
    }
    if constexpr (std::is_signed_v<U>) {
        if (bits > UINT32_MAX)
            return false;
        if (bits & 1)
            return true;
        bits >>= 1;
    } else if (bits > INT32_MAX)
        return false;
    // Keep only an unsigned width, never an observed aggregate or
    // an exact extremum. Even a column of zeros gets the one-bit type.
    upper = uint32_t((uint64_t{1} << std::bit_width(bits | 1)) - 1);
    return true;
}

namespace {
bool numeric(Kind k) {
    return fixed(k) || floating(k) || exact(k);
}

// The magnitude is a nonzero integer. Inspect only the necessary limbs.
size_t trailing_bits(const Integer& x) {
    size_t i = 0;
    while (true) {
        const auto word = x.extract(i, 64);
        if (word)
            return i + std::countr_zero(word);
        i += 64;
    }
}

Exact exact_binary(double value) {
    if (value == 0)
        return {};
    int e;
    const auto significand = static_cast<int64_t>(std::ldexp(std::frexp(value, &e), 53));
    const auto shift = std::countr_zero(static_cast<uint64_t>(significand));
    const auto n = Integer(significand / (int64_t{1} << shift));
    e += shift - 53;
    if (!e)
        return Exact(n);
    if (e > 0)
        return Exact(n * power(2, e).n);
    return Exact(n, power(2, -e).n);
}

// In lowest terms the denominator must be a power of two. Removing
// trailing zeros from the numerator leaves exactly the significant bits.
// Verify both ends of the exponent interval before scaling, including
// subnormals. No intermediate conversion through a rounded double.
template <class T> bool pack_exact(const Exact& q, T& out) {
    using L = std::numeric_limits<T>;
    if (q.n.zero()) {
        out = T{0};
        return true;
    }
    const auto denominator = q.d.bits() - 1;
    if (denominator > size_t(L::digits - L::min_exponent) || trailing_bits(q.d) != denominator)
        return false;
    const auto width = q.n.bits();
    if (width > denominator + L::max_exponent)
        return false;
    const auto shift = trailing_bits(q.n);
    if (width - shift > L::digits)
        return false;
    const auto mantissa = q.n.extract(shift, L::digits);
    const auto scaled = std::ldexp(static_cast<T>(mantissa), int(shift) - int(denominator));
    out = q.n.neg() ? -scaled : scaled;
    return true;
}

template <class T> bool pack_integer(const Exact& q, T& out) {
    if (!q.d.one())
        return false;
    if constexpr (std::is_signed_v<T>) {
        int64_t n;
        if (!q.n.fits_signed(n) || !std::in_range<T>(n))
            return false;
        out = static_cast<T>(n);
    } else {
        uint64_t n;
        if (!q.n.fits_unsigned(n) || !std::in_range<T>(n))
            return false;
        out = static_cast<T>(n);
    }
    return true;
}

template <class T, class U> bool pack_float(U value, T& out) {
    using L = std::numeric_limits<T>;
    if (!std::isfinite(value))
        return false;
    if constexpr (std::is_floating_point_v<T>) {
        if constexpr (sizeof(T) < sizeof(U))
            if (value > L::max() || value < -L::max())
                return false;
        out = static_cast<T>(value);
        return static_cast<U>(out) == value;
    } else {
        // max()+1 is an exact binary boundary even for uint64_t.
        const U high = std::ldexp(U{1}, L::digits);
        if (value < (L::is_signed ? -high : U{0}) || value >= high || value != std::trunc(value) ||
            (value == 0 && std::signbit(value)))
            return false;
        out = static_cast<T>(value);
        return true;
    }
}

template <class T, class U> bool from_integer(std::span<const U> input, T* dest, size_t& mismatch) {
    if constexpr (std::is_floating_point_v<T>) {
        // Isolate the loop that can be vectorized. Taking the magnitude
        // in unsigned arithmetic is defined even for INT64_MIN.
        constexpr auto digits = std::numeric_limits<T>::digits;
        if constexpr (std::numeric_limits<U>::digits > digits) {
            for (auto v : input) {
                auto mag = static_cast<uint64_t>(v);
                if constexpr (std::is_signed_v<U>)
                    if (v < 0)
                        mag = ~mag + 1;
                if (mag > (uint64_t{1} << digits) && std::bit_width(mag) > digits + std::countr_zero(mag))
                    return false;
                ++mismatch;
            }
        }
        for (size_t i = 0; i < input.size(); ++i)
            dest[i] = static_cast<T>(input[i]);
    } else {
        for (auto v : input) {
            if (!std::in_range<T>(v))
                return false;
            dest[mismatch++] = static_cast<T>(v);
        }
    }
    return true;
}

template <class T> V words(Kind target, const V& source, size_t& mismatch) {
    if constexpr (std::is_same_v<T, int32_t>) {
        if (fixed(source.kind) && !source.scalar() && source.size() >= Storage::progression_min) {
            auto compact = with_fixed(source.kind, [&]<class U>() -> std::shared_ptr<Storage> {
                if constexpr (std::numeric_limits<U>::digits > 31)
                    return Storage::compact_i32(elements<U>(source));
                else
                    return {};
            });
            if (compact) {
                mismatch = source.size();
                return {target, source.shape, false, std::move(compact)};
            }
        }
    }
    auto output = word_output(target, source.shape);
    if constexpr (std::is_same_v<T, int32_t>) {
        // On failure the usual ordered conversion below identifies
        // the first mismatch. A partial buffer cannot escape.
        if (fixed(source.kind) && !source.scalar() && with_fixed(source.kind, [&]<class U> {
                if constexpr (std::numeric_limits<U>::digits > 31)
                    return output.payload->narrow_i32(elements<U>(source));
                else
                    return false;
            })) {
            mismatch = source.size();
            return output;
        }
    }
    auto dest = static_cast<T*>(writable_words(output));
    if (fixed(source.kind)) {
        const auto packed = with_fixed(
            source.kind, [&]<class U> { return from_integer(elements<U>(source), dest, mismatch); });
        if (!packed)
            return {};
    } else if (exact(source.kind)) {
        for (const auto& q : elements<Exact>(source)) {
            if constexpr (std::is_integral_v<T>) {
                if (!pack_integer(q, dest[mismatch]))
                    return {};
            } else if (!pack_exact(q, dest[mismatch]))
                return {};
            ++mismatch;
        }
    } else {
        auto check = [&](auto values) {
            for (auto v : values) {
                if (!pack_float(v, dest[mismatch]))
                    return false;
                ++mismatch;
            }
            return true;
        };
        if (source.kind == Kind::f32 ? !check(elements<float>(source)) : !check(elements<double>(source)))
            return {};
    }
    return output;
}

V exacts(Kind target, const V& source, size_t& mismatch) {
    if (fixed(source.kind)) {
        auto value = widen_fixed(source);
        value.kind = target;
        return value;
    }
    if (exact(source.kind)) {
        if (target == Kind::integer)
            for (const auto& q : elements<Exact>(source)) {
                if (!q.d.one())
                    return {};
                ++mismatch;
            }
        auto value = materialize(source);
        value.kind = target;
        return value;
    }
    Numbers values;
    values.reserve(source.size());
    auto append = [&](auto input) {
        for (auto v : input) {
            if (!std::isfinite(v) || (v == 0 && std::signbit(v)) ||
                (target == Kind::integer && v != std::trunc(v)))
                return false;
            values.push_back(exact_binary(v));
            ++mismatch;
        }
        return true;
    };
    if (source.kind == Kind::f32 ? !append(elements<float>(source)) : !append(elements<double>(source)))
        return {};
    return stored(target, std::move(values), source.shape);
}

// Only the first unsuccessful index is observable. A private, partially
// written output cannot escape on mismatch.
V try_pack(Kind target, const V& source, size_t& mismatch) {
    if (target == source.kind) {
        if (floating(target)) {
            auto check = [&](auto input) {
                for (auto v : input) {
                    if (!std::isfinite(v))
                        return false;
                    ++mismatch;
                }
                return true;
            };
            if (target == Kind::f32 ? !check(elements<float>(source)) : !check(elements<double>(source)))
                return {};
        }
        return materialize(source);
    }
    if (exact(target))
        return exacts(target, source, mismatch);
    if (target == Kind::f32)
        return words<float>(target, source, mismatch);
    if (target == Kind::f64)
        return words<double>(target, source, mismatch);
    return with_fixed(target, [&]<class T> { return words<T>(target, source, mismatch); });
}
} // namespace

V pack_numbers(const V& target, const V& source) {
    if (!target.form || !target.scalar() || !numeric(target.kind))
        throw std::invalid_argument("expected a scalar numeric form");
    if (source.kind == Kind::any && !source.form && !source.size())
        return tag("packed", allocate(target, source.shape));
    if (!numeric(source.kind))
        throw std::invalid_argument("expected numeric data");
    if (source.form)
        return form(Kind::alternative);
    size_t mismatch = 0;
    auto packed = try_pack(target.kind, source, mismatch);
    return packed.payload ? tag("packed", std::move(packed)) : tag("mismatch", natural(mismatch));
}

HAP_ENTRY P hp_show(P, P data, P, Site site) {
    return result(site, [&] { return text(show(*data)); });
}

HAP_ENTRY P hp_represent(P target, P source, P, Site site) {
    if (target->form && target->scalar() && target->kind == Kind::text)
        return hp_utf8(nullptr, source, packing_tags, site);
    return result(site, [&] { return pack_numbers(*target, *source); });
}

// A verified lifted equation returns the packed scalar in one field on
// success. Replay the actual verb for nonnumeric calls and on any mismatch.
// Never pass a borrowed slice to user code or assume what failure means.
HAP_ENTRY P hp_convert_column(P target, P source, const char* name, Site projection, P fn, Site call) {
    return result(call, [&] {
        if (target->form && target->scalar() && numeric(target->kind) && !source->form &&
            numeric(source->kind) && source->size() && arena.depth < call_depth_limit) {
            size_t mismatch = 0;
            auto packed = try_pack(target->kind, *source, mismatch);
            if (packed.payload)
                return packed;
        }
        auto original = materialize(*source);
        auto tags = invoke(*fn, target, &original, call);
        return at(projection, [&] { return field(tags, name); });
    });
}
} // namespace hap::rt
