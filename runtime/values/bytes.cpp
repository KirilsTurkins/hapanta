#include "values/search.hpp"
#include "values/entry.hpp"
#include "array/block_text.hpp"
#include "array/byte_query.hpp"
#include "common/byte_shape.hpp"
#include "common/byte_reduction.hpp"
#include "common/byte_text.hpp"
#include "values/utf8.hpp"
#include "common/byte_edge.hpp"
#include "common/recurrence.hpp"
#include "core/algorithm.hpp"

namespace hap::rt::transient {
HAP_ENTRY Word hp_local_block_text(Word data, ByteKernel kernel, const char* table, Space* space,
                                    uint64_t dimensions) {
    std::string_view bytes;
    if (!byte_span(data, bytes) || bytes.empty() || bytes.size() > 16384)
        return 0;
    EncodedBlocks blocks(bytes.size(), ByteShape::read(dimensions), table);
    auto n = blocks.size(Space::span_limit);
    if (n == std::string::npos)
        return 0;
    auto dst = space->take<uint8_t>(std::max<size_t>(1, n));
    if (!dst || !blocks.write(reinterpret_cast<const uint8_t*>(bytes.data()), dst, kernel))
        return 0;
    return space->put(Layout::text, dst, n);
}

namespace {
const uint8_t* input(std::string_view bytes) {
    return reinterpret_cast<const uint8_t*>(bytes.data());
}
} // namespace

HAP_ENTRY Word hp_local_decode_digits(Word data, Word offset, unsigned base, Space*) {
    std::string_view bytes;
    const auto origin = scalar(offset);
    if ((offset && (origin & mask) != byte_tag) || !byte_span(data, bytes) || bytes.size() > 32)
        return 0;
    Integer decoded;
    int64_t n;
    return Integer::decode_bytes(bytes, base, static_cast<unsigned>(origin >> 3), decoded) &&
                   decoded.fits_signed(n)
               ? number_word(n)
               : 0;
}

// A sole applicable scalar byte rule can consume a whole borrowed
// vector with its original, fully verified map. All siblings must
// unambiguously require other scalar kinds. A general match, a form
// query or even one unrecognised sibling restores ordinary dispatch.
namespace {
const ByteCells* byte_rule(const Closure& closure) {
    const ByteCells* map = nullptr;
    for (const Rule& r : closure->rules) {
        if (r.dyad)
            continue;
        if (!r.rcell || r.rform || !r.right.form || !r.right.scalar() || r.right.kind == Kind::any ||
            r.right.kind > Kind::unit || r.residual || r.literal || r.effect)
            return nullptr;
        if (r.right.kind != Kind::u8)
            continue;
        if (map || !r.bytes.kernel || r.returns.form || r.index || r.counter || r.kernel || r.column_kernel ||
            r.words)
            return nullptr;
        map = &r.bytes;
    }
    return map;
}

} // namespace

// Capturing an immutable selector and checking a dynamic verb use
// exactly the same proof. A code address alone cannot select a rule.
ByteKernel sole_map(P fn, ByteMode mode) {
    if (!fn || !fn->scalar() || fn->form || fn->kind != Kind::verb || !fn->payload)
        return nullptr;
    auto owner = fn->payload->get_if<Closure>();
    if (!owner || !*owner || (*owner)->prepare || (*owner)->operation || (*owner)->cases ||
        (*owner)->rules.size() != 1)
        return nullptr;
    const auto* map = byte_rule(*owner);
    if (!map)
        return nullptr;
    const auto shape = ByteShape::read(map->dimensions);
    return shape.mode == mode && shape.input == 1 && shape.output == 1 ? map->kernel : nullptr;
}

namespace {
bool matches_map(Word verb, ByteKernel expected, ByteMode mode, Space& space) {
    if (!expected || !space.calls_left || space.depth >= call_depth_limit)
        return false;
    if (auto entry = bound(verb))
        return !entry->body && mode == ByteMode::predicate && entry->predicate == expected;
    return sole_map(handle(verb), mode) == expected;
}
} // namespace

HAP_ENTRY Word hp_local_mapped_text(Word verb, Word data, ByteKernel expected, Space* space, uint64_t code,
                                     Utf8Prefix prefix) {
    const auto shape = ByteText::read(code);
    std::string_view bytes;
    if (!matches_map(verb, expected, ByteMode::value, *space) ||
        !(shape.from_text ? text_span(data, bytes) : byte_span(data, bytes)) || bytes.empty() ||
        bytes.size() > 16384)
        return 0;
    --space->calls_left;
    auto dst = space->take<uint8_t>(bytes.size());
    if (!dst || expected(input(bytes), dst, bytes.size()))
        return 0;
    if (!shape.valid &&
        invalid_offset({reinterpret_cast<const char*>(dst), bytes.size()}, prefix) != bytes.npos)
        return 0;
    return space->put(Layout::text, dst, bytes.size());
}

// A consumer compiled from a complete truth table may inspect the
// input directly once the live selector and kernel are confirmed.
HAP_ENTRY Word hp_local_mapped_stream(Word verb, Word data, ByteKernel expected, Space* space) {
    if (!matches_map(verb, expected, ByteMode::predicate, *space))
        return 0;
    std::string_view bytes;
    if (!byte_span(data, bytes) || bytes.empty() || bytes.size() > predicate_limit)
        return 0;
    --space->calls_left;
    return data;
}

Word mapped_bytes(Word verb, Word data, Space& space) {
    std::string_view bytes;
    if (!byte_span(data, bytes) || bytes.empty() || bytes.size() > 16384)
        return 0;
    const auto* map = byte_rule(handle(verb)->get<Closure>());
    if (!map)
        return 0;
    const auto shape = ByteShape::read(map->dimensions);
    if (!shape.elementwise() || shape.input != 1 || shape.output != 1)
        return 0;
    auto dst = space.take<uint8_t>(bytes.size());
    if (!dst || map->kernel(input(bytes), dst, bytes.size()))
        return 0;
    return space.put(shape.mode == ByteMode::predicate ? Layout::flags : Layout::bytes, dst, bytes.size());
}

// The algorithm and its descriptor are the same verified pair used by
// the ordinary lowering. Only the storage of inputs and outputs differs.
HAP_ENTRY Word hp_local_expand(Word, Word data, Word, Space* space, ByteKernel kernel, uint64_t descriptor) {
    std::string_view bytes;
    const auto shape = ByteShape::read(descriptor);
    if (!byte_span(data, bytes) || bytes.empty() || bytes.size() > 4096 ||
        shape.mode != ByteMode::expansion || shape.output > 8)
        return 0;
    const auto size = bytes.size() * shape.output;
    // The final overlapping word store may extend beyond the logical end.
    auto dst = space->take<uint8_t>(size + sizeof(uint64_t));
    if (!dst)
        return 0;
    const auto n = kernel(input(bytes), dst, bytes.size());
    return n <= size ? enclose(*space, space->put(Layout::bytes, dst, n)) : 0;
}

HAP_ENTRY Word hp_local_reduce(Word seed, Word data, Word, Space* space, Checked step, unsigned layout) {
    std::string_view bytes;
    const auto shape = RecurrenceShape::read(layout);
    if (shape.mapping() || shape.countdown || shape.input != Scalar::u8 || !byte_span(data, bytes) ||
        bytes.size() > 65536)
        return 0;
    const auto initial = scalar(seed);
    if (shape.state == Scalar::u8 && (initial & mask) == byte_tag) {
        const auto first = static_cast<uint8_t>(initial >> 3);
        if (shape.scan) {
            if (bytes.empty())
                return data;
            auto out = space->take<uint8_t>(bytes.size());
            if (!out || step(&first, input(bytes), out, bytes.size()))
                return 0;
            return space->put(Layout::bytes, out, bytes.size());
        }
        uint8_t last = first;
        return step(&first, input(bytes), &last, bytes.size()) ? 0 : byte_word(last);
    }
    if (!shape.scan && shape.state == Scalar::i64 && (initial & mask) == fixed_tag) {
        const auto first = number_value(initial);
        int64_t last = first;
        return step(&first, input(bytes), &last, bytes.size()) ? 0 : fixed_word(last);
    }
    return 0;
}

namespace {
// Each 64-bit mask is consumed once. The result can use any space
// still available after earlier inputs and their descriptors.
template <class T>
size_t compact(std::span<T> out, uint8_t test, std::string_view bytes, CompareBytes code,
               std::string_view payload = {}) {
    static_assert(std::is_same_v<T, uint8_t> || std::is_same_v<T, uint32_t>);
    size_t count = 0;
    for (size_t i = 0; i < bytes.size(); i += 64) {
        const auto n = std::min<size_t>(64, bytes.size() - i);
        auto bits = code(&test, input(bytes) + i, nullptr, n);
        if (!bits)
            continue;
        const size_t room = out.size() - count;
        if (room<n&& static_cast<size_t>(std::popcount(bits))> room)
            return bytes.npos;
        if (bits == UINT64_MAX) {
            if constexpr (std::is_same_v<T, uint8_t>)
                std::memcpy(out.data() + count, payload.data() + i, 64);
            else
                for (unsigned j = 0; j < 64; ++j)
                    out[count + j] = static_cast<uint32_t>(i + j);
            count += 64;
            continue;
        }
        while (bits) {
            const auto index = i + std::countr_zero(bits);
            if constexpr (std::is_same_v<T, uint8_t>)
                out[count++] = static_cast<uint8_t>(payload[index]);
            else
                out[count++] = static_cast<uint32_t>(index);
            bits &= bits - 1;
        }
    }
    return count;
}

Word positions(uint8_t test, std::string_view bytes, CompareBytes code, Space& space, Layout layout) {
    return space.generate<uint32_t>(layout, bytes.size(),
                                    [&](std::span<uint32_t> out) { return compact(out, test, bytes, code); });
}

Word select_bytes(Word threshold, Word data, CompareBytes code, Space& space, Word values, Layout layout,
                  Utf8Prefix prefix) {
    const auto t = scalar(threshold);
    std::string_view bytes, payload;
    if ((t & mask) != byte_tag || !byte_span(data, bytes) || bytes.size() > ByteReduction::input_limit)
        return 0;
    if (data == values)
        payload = bytes;
    else if (!byte_span(values, payload) || payload.size() != bytes.size())
        return 0;
    return space.generate<uint8_t>(layout, bytes.size(), [&](std::span<uint8_t> out) {
        const auto count = compact(out, static_cast<uint8_t>(t >> 3), bytes, code, payload);
        if (layout == Layout::text && count != bytes.npos &&
            invalid_offset({reinterpret_cast<const char*>(out.data()), count}, prefix) != bytes.npos)
            return bytes.npos;
        return count;
    });
}
} // namespace

HAP_ENTRY Word hp_local_byte_select(Word threshold, Word data, CompareBytes code, Space* space,
                                     Word values) {
    return select_bytes(threshold, data, code, *space, values, Layout::bytes, nullptr);
}
HAP_ENTRY Word hp_local_byte_select_text(Word threshold, Word data, CompareBytes code, Space* space,
                                          Word values, Utf8Prefix prefix) {
    return select_bytes(threshold, data, code, *space, values, Layout::text, prefix);
}

// The producer retains the validation point. Each search can now
// examine the necessary prefix or suffix without allocating a mask.
HAP_ENTRY Word hp_local_byte_stream(Word data, Word threshold, Word, Space*) {
    std::string_view bytes;
    return (scalar(threshold) & mask) == byte_tag && byte_span(data, bytes) &&
                   bytes.size() <= ByteReduction::input_limit
               ? data
               : 0;
}
namespace {
size_t edge_distance(std::string_view data, uint8_t level, ByteEdge edge) {
    auto find = [&](auto matches) {
        if (edge.reverse) {
            for (size_t i = data.size(); i > 0; --i)
                if (matches(static_cast<uint8_t>(data[i - 1])))
                    return data.size() - i;
        } else {
            for (size_t i = 0; i < data.size(); ++i)
                if (matches(static_cast<uint8_t>(data[i])))
                    return i;
        }
        return data.npos;
    };
    switch (edge.test) {
    case BytePredicate::equal: {
        const auto c = static_cast<char>(level);
        if (!edge.reverse)
            return data.find(c);
        auto at = data.rfind(c);
        return at == data.npos ? at : data.size() - at - 1;
    }
    case BytePredicate::ne:
        return find([&](uint8_t c) { return c != level; });
    case BytePredicate::lt:
        return find([&](uint8_t c) { return c < level; });
    case BytePredicate::le:
        return find([&](uint8_t c) { return c <= level; });
    case BytePredicate::gt:
        return find([&](uint8_t c) { return c > level; });
    case BytePredicate::ge:
        return find([&](uint8_t c) { return c >= level; });
    }
    return data.npos;
}
} // namespace
HAP_ENTRY Word hp_local_find_edge(Word data, Word threshold, uint64_t mode, Space*) {
    auto t = scalar(threshold);
    std::string_view bytes;
    if ((t & mask) != byte_tag || !byte_span(data, bytes))
        return 0;
    auto at = edge_distance(bytes, static_cast<uint8_t>(t >> 3), ByteEdge::read(mode));
    return at == bytes.npos ? no_offset : number_word(static_cast<int64_t>(at));
}
HAP_ENTRY Word hp_local_byte_edge(Word data, Word threshold, uint64_t mode, Space* space) {
    auto offset = hp_local_find_edge(data, threshold, mode, nullptr);
    return ByteEdge::read(mode).unwrapped ? required_offset(offset) : search_result(*space, offset);
}

HAP_ENTRY Word hp_local_byte_positions(Word threshold, Word data, CompareBytes code, Space* space,
                                        uint64_t descriptor, Word target) {
    auto t = scalar(threshold);
    std::string_view bytes;
    if ((t & mask) != byte_tag || scalar(target) != form_word(Kind::u32) ||
        ByteQuery::read(descriptor).use != ByteUse::positions || !byte_span(data, bytes) ||
        bytes.size() > ByteReduction::input_limit)
        return 0;
    return positions(static_cast<uint8_t>(t >> 3), bytes, code, *space, Layout::indices);
}

// The generated decision accepts a byte cell only. In particular a
// one-element vector must reach its ordinary non-scalar guard fault.
HAP_ENTRY Word hp_local_byte_scalar(Word x, Word, Word, Space*) {
    const auto byte = scalar(x);
    return (byte & mask) == byte_tag ? byte : 0;
}

namespace {
// The span entry can use the short implementation without repeating
// scalar conversion, representation checks or the payload lookup.
Word short_query(uint8_t test, std::string_view bytes, CompareBytes code, Space* space, ByteUse use) {
    if (use == ByteUse::odd && bytes.empty())
        return 0;
    if (use == ByteUse::positions)
        return positions(test, bytes, code, *space, Layout::positions);
    const bool first = use == ByteUse::first_true || use == ByteUse::first_false;
    size_t count = 0;
    for (size_t i = 0; i < bytes.size(); i += 64) {
        const auto n = std::min<size_t>(64, bytes.size() - i);
        const auto all = UINT64_MAX >> (64 - n);
        const auto bits = code(&test, input(bytes) + i, nullptr, n);
        if (first) {
            const auto matches = use == ByteUse::first_true ? bits : (~bits & all);
            if (matches)
                return tag_value(*space, "found",
                                 number_word(static_cast<int64_t>(i + std::countr_zero(matches))));
        } else if (use == ByteUse::any && bits)
            return yes;
        else if (use == ByteUse::all && bits != all)
            return no;
        else if (use == ByteUse::count || use == ByteUse::odd)
            count += std::popcount(bits);
    }
    if (first)
        return tag_value(*space, "absent", nothing);
    if (use == ByteUse::count)
        return number_word(static_cast<int64_t>(count));
    return truth_word(use == ByteUse::all || (use == ByteUse::odd && count % 2));
}
} // namespace

HAP_ENTRY Word hp_local_byte_query(Word threshold, Word data, CompareBytes code, Space* space,
                                    uint64_t descriptor) {
    auto t = scalar(threshold);
    if ((t & mask) != byte_tag)
        return 0;
    const auto test = static_cast<uint8_t>(t >> 3);
    const auto use = ByteQuery::read(descriptor).use;
    if (use == ByteUse::flags) {
        auto x = scalar(data);
        if ((x & mask) != byte_tag) {
            std::string_view bytes;
            if (!byte_span(data, bytes))
                return 0;
            auto out = space->take<uint8_t>(std::max<size_t>(bytes.size(), 1));
            if (!out)
                return 0;
            if (!bytes.empty())
                code(&test, input(bytes), out, bytes.size());
            return space->put(Layout::flags, out, bytes.size());
        }
        const auto b = static_cast<uint8_t>(x >> 3);
        uint8_t out{};
        code(&test, &b, &out, 1);
        return truth_word(out != 0);
    }
    std::string_view bytes;
    if (!byte_span(data, bytes) || bytes.size() > ByteReduction::input_limit)
        return 0;
    return short_query(test, bytes, code, space, use);
}

HAP_ENTRY Word hp_local_byte_reduce(Word threshold, Word data, CompareBytes short_code, Space* space,
                                     uint64_t descriptor, ByteReduction::Kernel reduce) {
    std::string_view bytes;
    if (!byte_span(data, bytes) || bytes.size() > ByteReduction::input_limit)
        return 0;
    const auto t = scalar(threshold);
    if ((t & mask) != byte_tag)
        return 0;
    const auto level = static_cast<uint8_t>(t >> 3);
    const auto use = ByteQuery::read(descriptor).use;
    if (bytes.size() < ByteReduction::minimum)
        return short_query(level, bytes, short_code, space, use);
    const auto result = reduce(&level, input(bytes), bytes.size());
    switch (use) {
    case ByteUse::count:
        return number_word(static_cast<int64_t>(result));
    case ByteUse::odd:
        return truth_word((result & 1) != 0);
    case ByteUse::all:
        return truth_word(result == bytes.size());
    case ByteUse::any:
        return truth_word(result != bytes.size());
    case ByteUse::first_true:
    case ByteUse::first_false:
        return result == bytes.size() ? tag_value(*space, "absent", nothing)
                                      : tag_value(*space, "found", number_word(static_cast<int64_t>(result)));
    default:
        return 0;
    }
}

// A zero target means ordinary exact positions. The typed path
// still checks the requested representation before inspecting a byte.
HAP_ENTRY Word hp_local_byte_enumerate(Word threshold, Word data, CompareBytes short_code, Space* space,
                                        ByteReduction::Positions write, Word target) {
    const auto t = scalar(threshold);
    std::string_view bytes;
    if ((t & mask) != byte_tag || (target && scalar(target) != form_word(Kind::u32)) ||
        !byte_span(data, bytes) || bytes.size() > ByteReduction::input_limit)
        return 0;
    const auto level = static_cast<uint8_t>(t >> 3);
    const auto layout = target ? Layout::indices : Layout::positions;
    if (bytes.size() < ByteReduction::minimum)
        return positions(level, bytes, short_code, *space, layout);
    return space->generate<uint32_t>(layout, bytes.size(), [&](std::span<uint32_t> out) {
        const auto* start = input(bytes);
        auto* end = write(&level, start, out.data(), out.data() + out.size(),
                          start + (bytes.size() - ByteReduction::lanes));
        return end ? static_cast<size_t>(end - out.data()) : bytes.npos;
    });
}
} // namespace hap::rt::transient
