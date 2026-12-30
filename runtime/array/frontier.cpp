#include "core/inputs.hpp"
#include "core/slice.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <unordered_map>

namespace hap::rt {
namespace {
using Word = uint64_t;
using Advance = void (HAPANTA_CALL *)(Word* slope, const Word* const* equal, size_t count, size_t words);

template <class T, class Mask> P score(std::span<const T> rows, size_t width, Advance advance, Mask mask) {
    const auto words = (width + 63) / 64;
    std::array<Word, 8> small;
    std::vector<Word> large;
    if (words > small.size() / 2)
        large.resize(words * 2);
    auto* slope = large.empty() ? small.data() : large.data();
    for (size_t i = 0; i < words; ++i) {
        slope[2 * i] = UINT64_MAX;
        slope[2 * i + 1] = 0;
    }
    std::array<const Word*, 256> batch;
    size_t size = 0;
    for (auto v : rows) {
        batch[size++] = mask(v);
        if (size == batch.size()) {
            advance(slope, batch.data(), size, words);
            size = 0;
        }
    }
    if (size)
        advance(slope, batch.data(), size, words);
    // Ignore padding in the last word. Shifts and carries only flow
    // towards larger column indices, so padding cannot affect a score.
    const auto valid = UINT64_MAX >> ((64 - (width % 64)) % 64);
    slope[2 * words - 2] &= valid;
    slope[2 * words - 1] &= valid;
    size_t total = rows.size();
    for (size_t i = 0; i < words; ++i)
        total += std::popcount(slope[2 * i]);
    for (size_t i = 0; i < words; ++i)
        total -= std::popcount(slope[2 * i + 1]);
    return keep(natural(total));
}

template <class T> P frontier(std::span<const T> rows, std::span<const T> columns, Advance advance) {
    // Unit costs are symmetric. Keep the shorter dimension in the
    // carry chain even when the source traverses its transpose.
    if (columns.size() > rows.size())
        std::swap(rows, columns);
    const auto width = columns.size(), words = (width + 63) / 64;
    constexpr size_t limit = 1u << 20;
    if (words > limit / 256)
        return nullptr;
    auto compact = [](T v) { return uint64_t(v) < 256; };
    if (std::ranges::all_of(columns, compact)) {
        std::array<Word, 256 * 4> table;
        std::vector<Word> dynamic;
        if (words <= 4)
            std::fill_n(table.data(), words * 256, Word(0));
        else
            dynamic.resize(words * 256);
        auto* bits = dynamic.empty() ? table.data() : dynamic.data();
        for (size_t i = 0; i < width; ++i)
            bits[size_t(columns[i]) * words + (i >> 6)] |= Word(1) << (i & 63);
        std::vector<Word> absent;
        return score(rows, width, advance, [&](T v) {
            if (compact(v))
                return bits + size_t(v) * words;
            if (absent.empty())
                absent.resize(words);
            return absent.data();
        });
    }
    // Preserve full code points and negative symbols. Hash collisions
    // are always resolved by equality of the complete source value.
    std::unordered_map<T, size_t> indices;
    std::vector<Word> bits(words);
    for (size_t i = 0; i < width; ++i) {
        auto [p, fresh] = indices.try_emplace(columns[i], bits.size());
        if (fresh) {
            if (bits.size() > limit - words)
                return nullptr;
            bits.resize(bits.size() + words);
        }
        bits[p->second + (i >> 6)] |= Word(1) << (i & 63);
    }
    return score(rows, width, advance, [&](T v) {
        auto it = indices.find(v);
        return bits.data() + (it == indices.end() ? 0 : it->second);
    });
}
} // namespace

HAP_ENTRY P hp_try_frontier(P left, P right, Advance advance, Site site, uint64_t checked_extent,
                             Site fields) {
    return at(site, [&]() -> P {
        const auto a = projected(left, right, fields);
        const auto b = projected(left, right, fields);
        if (!a || !b || a->kind != b->kind || a->shape.size() != 1 || b->shape.size() != 1 ||
            named(a->shape) || named(b->shape) || !a->size() || !b->size())
            return nullptr;
        if (checked_extent) {
            auto n = projected(left, right, fields);
            uint64_t size;
            if (!n || !n->scalar() || n->kind != Kind::integer ||
                !n->get<Numbers>().front().n.fits_unsigned(size) || size != b->size())
                return nullptr;
        }
        switch (a->kind) {
        case Kind::u8:
        case Kind::flag:
            return frontier(elements<uint8_t>(*a), elements<uint8_t>(*b), advance);
        case Kind::i32:
            return frontier(elements<int32_t>(*a), elements<int32_t>(*b), advance);
        case Kind::u32:
        case Kind::character:
            return frontier(elements<uint32_t>(*a), elements<uint32_t>(*b), advance);
        default:
            return nullptr;
        }
    });
}
} // namespace hap::rt
