#include "values/integers.hpp"
#include "values/spellings.hpp"
#include "common/member_query.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <functional>

namespace hap::rt::transient {
namespace {
// Every input is checked as an entire concrete, unlabelled vector
// before an all/any query may stop. A scalar probe uses its own path.
template <class Test> Word observe(MemberUse use, size_t n, Space& space, Test test) {
    switch (use) {
    case MemberUse::all:
    case MemberUse::any: {
        const auto stop = use == MemberUse::any;
        for (size_t i = 0; i < n; ++i)
            if (test(i) == stop)
                return truth_word(stop);
        return truth_word(!stop);
    }
    case MemberUse::count:
    case MemberUse::odd: {
        if (use == MemberUse::odd && !n)
            return 0;
        size_t count = 0;
        for (size_t i = 0; i < n; ++i)
            count += test(i);
        return use == MemberUse::odd ? truth_word(count & 1) : number_word(static_cast<int64_t>(count));
    }
    case MemberUse::positions:
    case MemberUse::indices: {
        const auto layout = use == MemberUse::indices ? Layout::indices : Layout::positions;
        return space.generate<uint32_t>(layout, n, [&](std::span<uint32_t> out) {
            size_t used = 0;
            for (size_t i = 0; i < n; ++i) {
                if (!test(i))
                    continue;
                if (used == out.size())
                    return SIZE_MAX;
                out[used++] = static_cast<uint32_t>(i);
            }
            return used;
        });
    }
    case MemberUse::flags: {
        auto flags = space.take<uint8_t>(std::max<size_t>(1, n));
        if (!flags)
            return 0;
        for (size_t i = 0; i < n; ++i)
            flags[i] = test(i);
        return space.put(Layout::flags, flags, n);
    }
    }
    return 0;
}

// One-based indices keep the keys in their original storage. Each key
// is placed within a bounded distance of its home, so an unsuccessful
// lookup also has a fixed limit. An unplaceable set declines as a whole.
struct TextIndex {
    static constexpr unsigned probes = 16;
    const Spellings& keys;
    uint16_t* slots = nullptr;
    size_t wrap = 0;
    unsigned shift = 0;

    // Cover short keys with two or three in-bounds loads. The bucket
    // is only a starting point. Every hit compares the entire spelling.
    size_t bucket(std::string_view word) const {
        const auto n = word.size();
        if (n > 24)
            return std::hash<std::string_view>{}(word)&wrap;
        uint64_t value = n;
        if (n >= 8) {
            auto lane = [&](size_t offset) {
                uint64_t bits;
                std::memcpy(&bits, word.data() + offset, sizeof(bits));
                return bits;
            };
            value += std::rotl(lane(0), 23) + lane(n - 8);
            if (n > 16)
                value ^= std::rotl(lane(8), 41);
        } else
            for (unsigned char c : word)
                value = (value << 8) | c;
        value ^= value >> 32;
        return (value * 0x9e3779b97f4a7c15ULL) >> shift;
    }
    uint16_t* find(std::string_view word) const {
        auto pos = bucket(word);
        for (unsigned j = 0; j < probes; ++j) {
            auto slot = slots + pos;
            if (!*slot || equal_bytes(keys[*slot - 1], word))
                return slot;
            pos = (pos + 1) & wrap;
        }
        return nullptr;
    }
    bool build(Space& space) {
        if (keys.size > 8192)
            return false;
        const auto capacity = std::bit_ceil(keys.size * 2);
        slots = space.take<uint16_t>(capacity);
        if (!slots)
            return false;
        wrap = capacity - 1;
        shift = 64 - static_cast<unsigned>(std::bit_width(wrap));
        std::fill_n(slots, capacity, uint16_t{});
        for (size_t i = 0; i < keys.size; ++i) {
            auto slot = find(keys[i]);
            if (!slot)
                return false;
            *slot = static_cast<uint16_t>(i + 1);
        }
        return true;
    }
    bool contains(std::string_view word) const {
        auto slot = find(word);
        return slot && *slot;
    }
};

Word text_queries(MemberUse use, const Spellings& queries, const Spellings& keys, Space& space) {
    if (queries.size < 12 || keys.size < 16)
        return observe(use, queries.size, space, [&](size_t i) { return keys.contains(queries[i]); });
    // A decisive first query needs no table. Otherwise the first value
    // is the identity for the remaining all/any reduction.
    const size_t first = use == MemberUse::any || use == MemberUse::all;
    if (first && keys.contains(queries[0]) == (use == MemberUse::any))
        return truth_word(use == MemberUse::any);
    TextIndex table{keys};
    if (!table.build(space))
        return 0;
    return observe(use, queries.size - first, space,
                   [&](size_t i) { return table.contains(queries[i + first]); });
}

Word choices(Word x, const char* names, size_t count, MemberUse use, Space& space) {
    auto contains = [&](std::string_view query) {
        const auto code = field_code(query);
        auto at = names;
        for (size_t i = 0; i < count; ++i) {
            auto item = Field::read(at, 0);
            if (code == item.code && (!(code & full_name) || equal_bytes(query, item.key())))
                return true;
        }
        return false;
    };
    std::string_view s;
    if (use == MemberUse::flags && text_span(x, s))
        return truth_word(contains(s));
    Spellings queries;
    if (!queries.read(x))
        return 0;
    if (queries.size < 12 || count < 16)
        return observe(use, queries.size, space, [&](size_t i) { return contains(queries[i]); });
    auto items = space.take<TextItem>(count);
    if (!items)
        return 0;
    for (size_t i = 0; i < count; ++i)
        if (!items[i].assign(Field::read(names, 0).key()))
            return 0;
    return text_queries(use, queries, Spellings{items, nullptr, count}, space);
}

Word members(Word x, Word keys, MemberUse use, Space& space) {
    std::string_view alphabet, data;
    if (byte_span(keys, alphabet)) {
        const auto value = scalar(x);
        if (use == MemberUse::flags && (value & mask) == byte_tag)
            return truth_word(alphabet.find(static_cast<char>(value >> 3)) != alphabet.npos);
        if (!byte_span(x, data) || data.size() > 65536 || alphabet.size() > 65536)
            return 0;
        bool table[256]{};
        for (unsigned char c : alphabet)
            table[c] = true;
        return observe(use, data.size(), space,
                       [&](size_t i) { return table[static_cast<unsigned char>(data[i])]; });
    }
    if (flags_span(keys, alphabet)) {
        if (!flags_span(x, data) || data.size() > 65536 || alphabet.size() > 65536)
            return 0;
        const bool present[] = {alphabet.find(char{0}) != alphabet.npos,
                                alphabet.find(char{1}) != alphabet.npos};
        return observe(use, data.size(), space, [&](size_t i) { return present[data[i] != 0]; });
    }
    if (auto v = handle(keys); object(keys, Layout::integers) || (v && v->kind == Kind::integer)) {
        const auto value = scalar(x);
        if (use == MemberUse::flags && (value & mask) == number_tag) {
            if (auto items = object(keys, Layout::integers)) {
                auto first = static_cast<const Word*>(items->data);
                return truth_word(std::find(first, first + items->size, value) != first + items->size);
            }
        }
        auto values = small_integers(keys, space);
        auto queries = small_integers(x, space);
        if (!values.data() || !queries.data())
            return 0;
        return observe(use, queries.size(), space, [&](size_t i) {
            return std::find(values.begin(), values.end(), queries[i]) != values.end();
        });
    }
    Spellings queries, words;
    if (!words.read(keys))
        return 0;
    std::string_view word;
    if (use == MemberUse::flags && text_span(x, word))
        return truth_word(words.contains(word));
    if (!queries.read(x))
        return 0;
    return text_queries(use, queries, words, space);
}
} // namespace

HAP_ENTRY Word hp_local_choices(Word x, const char* names, size_t count, Space* space) {
    const auto mark = space->cursor;
    return space->finish(choices(x, names, count, MemberUse::flags, *space), mark);
}

HAP_ENTRY Word hp_local_member(Word x, Word keys, Word, Space* space) {
    const auto mark = space->cursor;
    return space->finish(members(x, keys, MemberUse::flags, *space), mark);
}

HAP_ENTRY Word hp_local_member_query(Word x, Word keys, Word descriptor, Space* space) {
    const auto query = MemberQuery::read(descriptor);
    const auto mark = space->cursor;
    auto answer = query.vocabulary
                      ? choices(x, reinterpret_cast<const char*>(keys), query.vocabulary, query.use, *space)
                      : members(x, keys, query.use, *space);
    return space->finish(answer, mark);
}
} // namespace hap::rt::transient
