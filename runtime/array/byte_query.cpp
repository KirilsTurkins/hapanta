#include "array/array.hpp"
#include "array/binary.hpp"
#include "common/binary.hpp"
#include "core/text_output.hpp"
#include "text/utf8.hpp"
#include "core/byte_output.hpp"
#include "core/fixed.hpp"
#include "core/word_output.hpp"
#include <limits>
#include "array/byte_query.hpp"
#include "array/lookup.hpp"

#include <bit>
#include "core/matches.hpp"
#include "core/slice.hpp"

namespace hap::rt {
namespace {
V where(const V& x, bool count) {
    if (x.kind != Kind::flag || x.shape.size() != 1)
        throw std::invalid_argument("⍸ expects a flag vector");
    if (x.form)
        return form(Kind::integer, count ? Shape{} : vector_shape(unknown));
    const auto flags = elements<uint8_t>(x);
    if (count)
        return natural(static_cast<size_t>(std::count(flags.begin(), flags.end(), uint8_t{1})));
    Numbers values;
    for (size_t i = 0; i < flags.size(); ++i)
        if (flags[i])
            values.emplace_back(Integer::natural(i));
    auto shape = vector_shape(values.size());
    return stored(Kind::integer, std::move(values), shape);
}

struct ByteMatches {
    CompareBytes code;
    const uint8_t* threshold;
    std::span<const uint8_t> data;
    size_t size() const {
        return data.size();
    }
    uint64_t mask(size_t base, size_t count) const {
        return code(threshold, data.data() + base, nullptr, count);
    }
    template <class F> void blocks(F visit) const {
        for (size_t i = 0; i < size(); i += 64)
            visit(i, mask(i, std::min<size_t>(64, size() - i)));
    }
    size_t count() const {
        size_t n = 0;
        blocks([&](size_t, uint64_t bits) { n += std::popcount(bits); });
        return n;
    }
    template <class F> void each(F put) const {
        blocks([&](size_t base, uint64_t bits) {
            while (bits) {
                put(base + std::countr_zero(bits));
                bits &= bits - 1;
            }
        });
    }
};
// Make allocation proportional to the number of matches. The limit
// applies only to actual positions, including zero on a one-bit result.
template <class Enumerate> V packed(const V& target, size_t count, Enumerate each) {
    auto out = word_output(target.kind, vector_shape(count));
    with_fixed(target.kind, [&]<class T> {
        auto dst = out.write<std::vector<T>>().data();
        each([&](size_t index) {
            if (index > static_cast<size_t>(std::numeric_limits<T>::max()))
                throw std::overflow_error("position " + std::to_string(index) + " does not fit " +
                                          type_name(target));
            *dst++ = static_cast<T>(index);
        });
    });
    return out;
}
void check_target(const V& target) {
    if (!target.form || !target.scalar() || (target.kind != Kind::integer && !fixed(target.kind)))
        throw std::invalid_argument("⍸ expects a scalar integer form on the left");
}
V typed_where(const V& target, const V& x) {
    check_target(target);
    if (target.kind == Kind::integer)
        return where(x, false);
    if (x.kind != Kind::flag || x.shape.size() != 1)
        throw std::invalid_argument("⍸ expects a flag vector");
    if (x.form)
        return form(target.kind, vector_shape(unknown));
    const auto flags = elements<uint8_t>(x);
    const auto n = static_cast<size_t>(std::count(flags.begin(), flags.end(), uint8_t{1}));
    return packed(target, n, [&](auto put) {
        for (size_t i = 0; i < flags.size(); ++i)
            if (flags[i])
                put(i);
    });
}

V positions(const V& target, const ByteMatches& input) {
    check_target(target);
    if (target.kind == Kind::integer)
        return selection::indices(input, nullptr);
    return packed(target, input.count(), [&](auto put) { input.each(put); });
}

// Consume a predicate mask directly. An entire accepted block can be
// copied as a run. Sparse blocks only touch the selected words.
template <size_t Width> void compact(const ByteMatches& input, const void* source, void* output) {
    auto src = static_cast<const uint8_t*>(source);
    auto dst = static_cast<uint8_t*>(output);
    input.blocks([&](size_t base, uint64_t bits) {
        if (bits == UINT64_MAX) {
            std::memcpy(dst, src + base * Width, 64 * Width);
            dst += 64 * Width;
            return;
        }
        while (bits) {
            const auto i = base + std::countr_zero(bits);
            std::memcpy(dst, src + i * Width, Width);
            dst += Width;
            bits &= bits - 1;
        }
    });
}

V compact_words(const ByteMatches& input, const V& values) {
    auto shape = values.shape;
    shape.front() = {values.shape.front().name, input.count(), {}};
    const auto kind = values.kind == Kind::character ? Kind::u32 : values.kind;
    auto out = word_output(kind, std::move(shape));
    if (out.size()) {
        auto src = input_data(values);
        auto dst = writable_words(out);
        switch (kind == Kind::flag ? 1u : binary_width(spelling(kind))) {
        case 1:
            compact<1>(input, src, dst);
            break;
        case 2:
            compact<2>(input, src, dst);
            break;
        case 4:
            compact<4>(input, src, dst);
            break;
        case 8:
            compact<8>(input, src, dst);
            break;
        default:
            throw std::logic_error("invalid selection width");
        }
    }
    out.kind = values.kind;
    return out;
}

V compact_text(const ByteMatches& input, const V& values) {
    if (values.kind == Kind::u8) {
        return generate_text(input.count(), [&](uint8_t* dst) {
            size_t n = 0;
            auto bytes = elements<uint8_t>(values);
            input.each([&](size_t i) { dst[n++] = bytes[i]; });
            auto text = std::string_view(reinterpret_cast<char*>(dst), n);
            auto bad = invalid_utf8(text);
            if (bad != text.npos)
                throw std::invalid_argument("invalid UTF-8 at byte " + std::to_string(bad));
            return n;
        });
    }
    auto points = elements<uint32_t>(values);
    // For large sparse results retain only the necessary capacity.
    const auto bound = (points.size() > 4096 ? input.count() : points.size()) * 4;
    return generate_text(bound, [&](uint8_t* dst) {
        size_t bytes = 0, index = 0;
        input.each([&](size_t i) {
            const auto cp = points[i];
            if (!valid_scalar(cp))
                throw std::invalid_argument("invalid Unicode scalar at index " + std::to_string(index));
            bytes += write_scalar(cp, dst + bytes);
            ++index;
        });
        return bytes;
    });
}

P select_bytes(P threshold, P data, CompareBytes code, Site sites, ByteQuery q, P values, bool encode) {
    const auto selection = sites + std::strlen(sites) + 1;
    const auto decode = encode ? selection + std::strlen(selection) + 1 : nullptr;
    if (!threshold->form && !data->form && !values->form && threshold->scalar() &&
        threshold->kind == Kind::u8 && data->kind == Kind::u8 && data->shape.size() == 1 &&
        values->shape.size() == 1 && data->size() == values->size() &&
        (!named(data->shape) || data->shape[0].name == values->shape[0].name)) {
        const ByteMatches input{code, elements<uint8_t>(*threshold).data(), elements<uint8_t>(*data)};
        const auto kind = values->kind;
        if (encode && !named(values->shape) &&
            (kind == Kind::u8 || kind == Kind::character || kind == Kind::u32))
            return result(decode, [&] { return compact_text(input, *values); });
        if (!encode && (fixed(kind) || floating(kind) || kind == Kind::flag || kind == Kind::character))
            return result(selection, [&] { return compact_words(input, *values); });
    }
    auto flags = compare_bytes(q.test, q.threshold_left, threshold, data, sites);
    auto filtered = at(selection, [&] { return select(materialize(*values), flags); });
    if (!encode)
        return keep(std::move(filtered));
    return result(decode, [&] { return decode_text(form(Kind::text), filtered); });
}
V query(const ByteMatches& input, ByteUse use) {
    if (use == ByteUse::positions)
        return selection::indices(input, nullptr);
    const auto first = use == ByteUse::first_true || use == ByteUse::first_false;
    if (!input.size() && !first && use >= ByteUse::all)
        return identity(use == ByteUse::all   ? Math::land
                        : use == ByteUse::any ? Math::lor
                                              : Math::lxor,
                        Kind::flag);
    size_t total = 0;
    for (size_t i = 0; i < input.size(); i += 64) {
        const auto n = std::min<size_t>(64, input.size() - i);
        const auto bits = input.mask(i, n);
        if (first) {
            const auto matches = use == ByteUse::first_true ? bits : (~bits & (UINT64_MAX >> (64 - n)));
            if (matches)
                return location(i + std::countr_zero(matches));
            continue;
        }
        if (use == ByteUse::any && bits)
            return flag(true);
        if (use == ByteUse::all && bits != (UINT64_MAX >> (64 - n)))
            return flag(false);
        if (use == ByteUse::count || use == ByteUse::odd)
            total += std::popcount(bits);
    }
    if (first)
        return location(unknown);
    if (use == ByteUse::count)
        return natural(total);
    return flag(use == ByteUse::all || (use == ByteUse::odd && total % 2));
}

// A call may receive a form, a scalar or a multidimensional block from
// dynamic data. Repeat the original operations at their two source sites.
V replay(ByteQuery q, P threshold, P data, Site comparison, Site consumer) {
    auto flags = compare_bytes(q.test, q.threshold_left, threshold, data, comparison);
    if (q.use == ByteUse::flags)
        return flags;
    if (q.use <= ByteUse::count)
        return where(flags, q.use == ByteUse::count);
    if (q.use == ByteUse::first_true || q.use == ByteUse::first_false)
        return lookup_keys(flags, flag(q.use == ByteUse::first_true));
    const auto op = q.use == ByteUse::all ? Math::land : q.use == ByteUse::any ? Math::lor : Math::lxor;
    return reduce(q.tree ? Reduction::tree : Reduction::fold, op, nullptr, flags, "", consumer);
}
} // namespace

HAP_ENTRY P hp_typed_where(P target, P x, P, Site site) {
    return result(site, [&] { return typed_where(*target, *x); });
}
HAP_ENTRY P hp_byte_positions(P threshold, P data, CompareBytes code, Site sites, uint64_t descriptor,
                               P target) {
    const auto site = sites + std::string_view(sites).size() + 1;
    return result(site, [&] {
        if (!threshold->form && !data->form && threshold->kind == Kind::u8 && data->kind == Kind::u8 &&
            threshold->scalar() && data->shape.size() == 1) {
            return positions(*target, {code, elements<uint8_t>(*threshold).data(), elements<uint8_t>(*data)});
        }
        const auto q = ByteQuery::read(descriptor);
        auto flags = compare_bytes(q.test, q.threshold_left, threshold, data, sites);
        return typed_where(*target, flags);
    });
}
HAP_ENTRY P hp_byte_select(P threshold, P data, CompareBytes code, Site sites, uint64_t descriptor,
                            P values) {
    return select_bytes(threshold, data, code, sites, ByteQuery::read(descriptor), values, false);
}
HAP_ENTRY P hp_byte_select_text(P threshold, P data, CompareBytes code, Site sites, uint64_t descriptor,
                                 P values) {
    return select_bytes(threshold, data, code, sites, ByteQuery::read(descriptor), values, true);
}
HAP_ENTRY P hp_where(P, P x, P, Site site) {
    return result(site, [&] { return where(*x, false); });
}
HAP_ENTRY P hp_where_count(P, P x, P, Site site) {
    return result(site, [&] { return where(*x, true); });
}
HAP_ENTRY P hp_byte_query(P threshold, P data, CompareBytes code, Site comparison, uint64_t descriptor,
                           Site consumer) {
    return result(consumer, [&] {
        const auto q = ByteQuery::read(descriptor);
        if (!threshold->form && !data->form && threshold->kind == Kind::u8 && data->kind == Kind::u8 &&
            threshold->scalar()) {
            auto t = elements<uint8_t>(*threshold).data();
            auto values = elements<uint8_t>(*data);
            if (q.use == ByteUse::flags) {
                auto out = byte_output(Kind::flag, data->shape);
                if (values.size())
                    code(t, values.data(), out.write<Bytes>().data(), values.size());
                return out;
            }
            if (data->shape.size() == 1)
                return query({code, t, values}, q.use);
        }
        return replay(q, threshold, data, comparison, consumer);
    });
}
} // namespace hap::rt
