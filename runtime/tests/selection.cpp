#include "values/space.hpp"
#include "values/utf8.hpp"
#include "array/byte_query.hpp"
#include "common/byte_partition.hpp"
#include "common/byte_window.hpp"
#include "common/byte_reduction.hpp"
#include "common/member_query.hpp"
#include <array>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace hap::rt::transient {
extern "C" Word hp_local_match_parts(Word, Word, Word, Space*, Word, uint64_t);
extern "C" Word hp_local_split_ascii(const BytePartition::Text*, Word, Utf8Prefix, Space*);
extern "C" Word hp_local_split_text(Word, Word, Utf8Prefix, Space*);
extern "C" Word hp_local_segment_text(Word, Word, Word, Space*);
extern "C" Word hp_local_split_count(Word, Word, Utf8Prefix, Space*);
extern "C" Word hp_local_split_empty(Word, Word, Word, Space*, Utf8Prefix);
extern "C" Word hp_local_split_item(Word, Word, Word, Space*, Utf8Prefix);
extern "C" Word hp_local_replace_text(Word, Word, Word, Space*, Utf8Prefix, BytePartition::Rewrite);
extern "C" Word hp_local_byte_enumerate(Word, Word, CompareBytes, Space*, ByteReduction::Positions, Word);
extern "C" Word hp_local_byte_positions(Word, Word, CompareBytes, Space*, uint64_t, Word);
extern "C" Word hp_local_byte_select(Word, Word, CompareBytes, Space*, Word);
extern "C" Word hp_local_typed_where(Word, Word, Word, Space*);
extern "C" Word hp_local_partition(Word, BytePartition::Scan, const uint8_t*, Space*);
extern "C" Word hp_local_member_query(Word, Word, Word, Space*);
extern "C" Word hp_local_shape_rank(Word, Word, Word, Space*);
extern "C" Word hp_local_axis_count(Word, Word, Word, Space*);
extern "C" Word hp_local_shape_item(Word, Word, Word, Space*);
extern "C" Word hp_local_axis_item(Word, Word, Word, Space*);
} // namespace hap::rt::transient

namespace {
using namespace hap;
using namespace hap::rt;
using namespace hap::rt::transient;

void check(bool ok) {
    if (!ok)
        throw std::runtime_error("invalid selection");
}

size_t blocks;
uint64_t HAPANTA_CALL match(const uint8_t* level, const uint8_t* bytes, uint8_t* flags, size_t n) {
    check(n && n <= 64 && !flags);
    ++blocks;
    uint64_t bits = 0;
    for (size_t i = 0; i < n; ++i)
        if (bytes[i] >= *level)
            bits |= uint64_t{1} << i;
    return bits;
}

uint32_t* HAPANTA_CALL enumerate_bytes(const uint8_t* level, const uint8_t* first, uint32_t* out, uint32_t* limit,
                          const uint8_t* last) {
    ++blocks;
    const auto n = last - first + ByteReduction::lanes;
    for (ptrdiff_t i = 0; i < n; ++i) {
        if (first[i] < *level)
            continue;
        if (out == limit)
            return nullptr;
        *out++ = static_cast<uint32_t>(i);
    }
    return out;
}

void enumeration() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    std::string input(65537, 0);
    const auto bytes = space.span(Layout::bytes, std::string_view(input).substr(0, 65536));
    const auto large = space.span(Layout::bytes, input);
    const auto short_input = space.span(Layout::bytes, std::string_view(input).substr(0, 31));
    auto run = [&](Word data, Word target) {
        blocks = 0;
        return hp_local_byte_enumerate(byte_word(1), data, match, &space, enumerate_bytes, target);
    };
    const auto mark = space.cursor = Space::capacity - sizeof(Node) - 32 * sizeof(uint32_t);
    check(!run(large, 0) && !blocks && space.cursor == mark);
    check(!run(bytes, form_word(Kind::u8)) && !blocks && space.cursor == mark);
    check(!run(bytes, yes) && !blocks && space.cursor == mark);
    std::fill_n(input.begin(), 31, char{1});
    auto small = object(run(short_input, 0), Layout::positions);
    check(small && small->size == 31 && blocks == 1 && space.cursor == Space::capacity);
    space.cursor = mark;
    input[65535] = 1;
    auto full = object(run(bytes, form_word(Kind::u32)), Layout::indices);
    check(full && full->size == 32 && blocks == 1 && space.cursor == Space::capacity &&
          static_cast<const uint32_t*>(full->data)[31] == 65535);
    space.cursor = mark;
    input[65534] = 1;
    check(!run(bytes, 0) && blocks == 1 && space.cursor == mark);
    input[0] = 0;
    full = object(run(bytes, 0), Layout::positions);
    check(full && full->size == 32 && space.cursor == Space::capacity &&
          static_cast<const uint32_t*>(full->data)[0] == 1);
}

void range_matches() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    for (auto low : {-PartMatch::limit, int64_t{-1}, int64_t{0}, PartMatch::limit - 1})
        for (auto high : {-PartMatch::limit, int64_t{-1}, int64_t{0}, PartMatch::limit - 1})
            for (bool different : {true, false}) {
                const PartMatch plan{low, high, different};
                const auto decoded = PartMatch::read(plan.encode());
                check(plan.valid() && decoded.left == low && decoded.right == high &&
                      decoded.different == different);
            }
    check(!PartMatch{PartMatch::limit, 0, false}.valid() &&
          !PartMatch{0, -PartMatch::limit - 1, false}.valid());
    std::array<uint32_t, 3> lo{0, 3, 5}, hi{3, 5, 9};
    std::string source = "<a><><\xce\xbb>";
    auto data = space.span(Layout::bytes, source);
    auto starts = space.put(Layout::indices, lo.data(), lo.size());
    auto stops = space.put(Layout::indices, hi.data(), hi.size());
    auto missing = space.put(Layout::indices, hi.data(), 2);
    auto empty = space.put(Layout::indices, hi.data(), 0);
    std::array<TextItem, 3> names;
    check(names[0].assign("a") && names[1].assign("") && names[2].assign("\xce\xbb"));
    auto expected = space.put(Layout::strings, names.data(), names.size());
    auto fewer = space.put(Layout::strings, names.data(), 2);
    auto owned = stored(Kind::text, Strings{"a", "", "\xce\xbb"}, vector_shape(3));
    auto mark = space.cursor;
    // Leave no room for an intermediate array. Use the same input
    // descriptors both with and without ownership at the ABI boundary.
    space.cursor = Space::capacity;
    const auto test = [&](Word words, Word want) {
        for (bool different : {false, true}) {
            const auto code = PartMatch{1, -1, different}.encode();
            const auto result = hp_local_match_parts(starts, stops, data, &space, words, code);
            check(result == (different && want ? truth_word(want == no) : want) &&
                  space.cursor == Space::capacity);
        }
    };
    test(expected, yes);
    test(borrow(&owned), yes);
    test(fewer, no);
    test(data, 0);
    test(number_word(1), 0);
    constexpr auto control = PartMatch{1, -1, false}.encode();
    check(!hp_local_match_parts(starts, missing, data, &space, expected, control));
    check(!hp_local_match_parts(empty, empty, data, &space, expected, control));
    check(!hp_local_match_parts(starts, stops, data, &space, expected, PartMatch{-1, 0, false}.encode()));
    check(!hp_local_match_parts(starts, stops, data, &space, expected, PartMatch{0, 1, false}.encode()));
    for (size_t i = 0; i < names.size(); ++i) {
        auto saved = names[i];
        check(names[i].assign("other"));
        test(expected, no);
        names[i] = saved;
    }
    check(names[0].assign("bad first key"));
    source[7] = '\x80';
    source[6] = '\xff';
    test(expected, 0);
    test(fewer, 0);
    source[6] = '\xce';
    source[7] = '\xbb';
    hi[2] = 8;
    test(expected, 0);
    hi[2] = 7;
    test(expected, no);
    hi[2] = 6;
    test(expected, 0);
    hi[2] = UINT32_MAX;
    test(expected, 0);
    check(!hp_local_match_parts(starts, stops, data, &space, expected, PartMatch{0, 1, false}.encode()));
    space.cursor = mark;
}

void segments() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    const auto empty = space.span(Layout::text, "");
    const auto a = space.span(Layout::text, "a");
    const auto aa = space.span(Layout::text, "aa");
    const auto aaa = space.span(Layout::text, "aaa");
    const auto edit = space.span(Layout::text, "!");
    const auto invalid = space.span(Layout::text, "\x80");
    const auto mark = space.cursor;
    auto read = [](Word word) {
        std::string_view text;
        check(text_span(word, text));
        return text;
    };
    check(!hp_local_split_text(empty, aaa, nullptr, &space));
    check(!hp_local_split_count(a, invalid, nullptr, &space));
    check(!hp_local_split_count(invalid, aaa, nullptr, &space));
    check(hp_local_split_count(aa, aaa, nullptr, &space) == number_word(2));
    check(hp_local_split_count(a, empty, nullptr, &space) == number_word(1));
    check(hp_local_split_empty(a, empty, 0, &space, nullptr) == no);
    check(hp_local_split_empty(a, empty, 1, &space, nullptr) == yes);
    check(!hp_local_split_empty(empty, a, 1, &space, nullptr));
    check(!hp_local_split_item(aa, aaa, number_word(-3), &space, nullptr));
    check(!hp_local_split_item(aa, aaa, wide_word(2), &space, nullptr));
    check(!hp_local_split_item(aa, aaa, yes, &space, nullptr));
    check(space.cursor == mark);
    check(read(hp_local_split_item(aa, aaa, number_word(-1), &space, nullptr)) == "a");
    check(read(hp_local_split_item(aa, aaa, index_word(0), &space, nullptr)).empty());
    check(read(hp_local_replace_text(aa, aaa, edit, &space, nullptr, nullptr)) == "!a");
    check(read(hp_local_replace_text(a, aaa, empty, &space, nullptr, nullptr)).empty());
    std::string long_run(65536, 'a');
    const auto repeat = space.span(Layout::text, long_run);
    check(hp_local_split_count(a, repeat, nullptr, &space) == number_word(65537));
    check(read(hp_local_split_item(a, repeat, index_word(65536), &space, nullptr)).empty());
    const auto retained = space.cursor;
    check(!hp_local_split_text(a, repeat, nullptr, &space) && space.cursor == retained);
    check(!hp_local_replace_text(a, repeat, edit, &space, nullptr, nullptr) && space.cursor == retained);
    const auto raw = space.span(Layout::bytes, "a\xff");
    const auto sep = space.span(Layout::bytes, "a");
    const auto before = space.cursor;
    check(!hp_local_segment_text(sep, raw, 0, &space) && space.cursor == before);

    for (size_t left : {size_t{0}, size_t{8}, size_t{16}, size_t{24}, size_t{32}, size_t{40}}) {
        space.cursor = Space::capacity - left;
        const auto cursor = space.cursor;
        check(!hp_local_split_text(aa, aaa, nullptr, &space) && space.cursor == cursor);
    }
    space.cursor = Space::capacity - sizeof(Node) - 2 * sizeof(TextItem);
    const auto fields = object(hp_local_split_text(aa, aaa, nullptr, &space), Layout::strings);
    check(space.cursor == Space::capacity && fields && fields->size == 2);
    const auto items = static_cast<const TextItem*>(fields->data);
    check(std::string_view(items[0]).empty() && std::string_view(items[1]) == "a");
    space.cursor = Space::capacity - sizeof(Node) - 8;
    const auto last = space.cursor;
    check(!hp_local_replace_text(a, repeat, edit, &space, nullptr, nullptr) && space.cursor == last);
    check(!hp_local_replace_text(a, aaa, aaa, &space, nullptr, nullptr) && space.cursor == last);
    check(read(hp_local_replace_text(a, aaa, edit, &space, nullptr, nullptr)) == "!!!");
    check(space.cursor == Space::capacity);
}

void bounds() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    auto positions = [&](Word data) {
        blocks = 0;
        const ByteQuery descriptor{BytePredicate::ge, ByteUse::positions, false, false};
        return object(hp_local_byte_positions(byte_word(1), data, match, &space, descriptor.encode(),
                                              form_word(Kind::u32)),
                      Layout::indices);
    };
    for (size_t n : {0, 1, 63, 64, 65, 127, 128, 129, 4097}) {
        space.cursor = 0;
        std::string input(n, 1);
        auto data = space.span(Layout::bytes, input);
        const auto mark = space.cursor;
        auto found = positions(data);
        check(found && found->size == n && blocks == (n + 63) / 64);
        check(space.cursor - mark == sizeof(Node) + std::max<size_t>(1, (n + 1) / 2) * 8);
        for (size_t i = 0; i < n; ++i)
            check(static_cast<const uint32_t*>(found->data)[i] == i);
        const auto bits = space.span(Layout::flags, input);
        const auto typed =
            object(hp_local_typed_where(form_word(Kind::u32), bits, 0, &space), Layout::indices);
        check(typed && typed->size == n);
        auto filtered = object(hp_local_byte_select(byte_word(1), data, match, &space, data), Layout::bytes);
        check(filtered && contents(*filtered) == input);
    }

    // Only the descriptor and two positions fit. A sparse result may
    // use the end of the region even when its input is much larger.
    space.cursor = 0;
    std::string input(65536, 0);
    input.front() = 1;
    input.back() = 1;
    auto data = space.span(Layout::bytes, input);
    const auto mark = space.cursor = Space::capacity - sizeof(Node) - 8;
    auto sparse = positions(data);
    check(sparse && sparse->size == 2 && blocks == 1024 && space.cursor == Space::capacity);
    const auto offsets = static_cast<const uint32_t*>(sparse->data);
    check(offsets[0] == 0 && offsets[1] == 65535);
    check(!positions(data) && !blocks && space.cursor == Space::capacity);
    space.cursor = mark;
    input[63] = 1;
    check(!positions(data) && space.cursor == mark);
    std::fill(input.begin(), input.end(), char{1});
    check(!positions(data) && space.cursor == mark && blocks == 1);
    check(!hp_local_byte_select(byte_word(1), data, match, &space, data) && space.cursor == mark);

    // Reusing the suffix cannot overwrite a shorter result.
    space.cursor = 0;
    data = space.span(Layout::bytes, input);
    const auto start = space.cursor;
    check(!positions(data) && space.cursor == start);
    std::fill(input.begin(), input.end(), char{0});
    for (size_t i = 0; i < 257; ++i)
        input[i * 255] = 1;
    sparse = positions(data);
    check(sparse && sparse->size == 257 && blocks == 1024);
    check(space.cursor == start + sizeof(Node) + 129 * 8);
    std::memset(space.bytes + space.cursor, 0xcd, Space::capacity - space.cursor);
    check(static_cast<const uint32_t*>(sparse->data)[256] == 65280);
}

template <unsigned N>
void HAPANTA_CALL scan_markers(const uint8_t* first, const uint8_t* last, uint64_t* masks, const uint8_t* levels) {
    ++blocks;
    for (;;) {
        for (unsigned j = 0; j < N; ++j) {
            uint64_t bits = 0;
            for (unsigned k = 0; k < BytePartition::chunk; ++k)
                if (first[k] == levels[j])
                    bits |= uint64_t{1} << k;
            *masks++ = bits;
        }
        if (first == last)
            return;
        first += std::min<size_t>(BytePartition::chunk, last - first);
    }
}

uint32_t HAPANTA_CALL scan_delimiter(const uint8_t* first, const uint8_t* last, uint64_t* masks, const uint8_t* levels) {
    scan_markers<1>(first, last, masks, levels);
    return std::any_of(first, last + BytePartition::chunk, [](uint8_t c) { return c >= 128; });
}
void ascii_splits() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    const BytePartition::Text plan{scan_delimiter, '/'};
    auto validate = [](const char*, size_t) HAPANTA_CALL -> size_t {
        // A non-null prefix checker may decline the entire prefix.
        ++blocks;
        return 0;
    };
    for (size_t n = 1; n <= 193; ++n) {
        for (const auto offset : {size_t{0}, n / 2, n - 1}) {
            space.cursor = 0;
            std::string source(n, '/');
            source[offset] = static_cast<char>(0x80);
            const auto arg = space.span(Layout::text, source);
            const auto mark = space.cursor;
            check(!hp_local_split_ascii(&plan, arg, validate, &space) && space.cursor == mark);
        }
    }
    for (const size_t length : {1023, 1024, 1025, 1087, 1088, 2049, 65536, 65537}) {
        space.cursor = 0;
        std::string input(length, 'x');
        for (size_t i = 1022; i < length; i += 1024)
            input[i] = '/';
        const auto count = 1 + static_cast<size_t>(std::count(input.begin(), input.end(), '/'));
        const auto arg = space.span(Layout::text, input);
        const auto limit = Space::capacity - sizeof(Node) - count * sizeof(TextItem);
        space.cursor = limit + sizeof(TextItem);
        check(!hp_local_split_ascii(&plan, arg, validate, &space) &&
              space.cursor == limit + sizeof(TextItem));
        space.cursor = limit;
        blocks = 0;
        auto list = object(hp_local_split_ascii(&plan, arg, validate, &space), Layout::strings);
        if (length > 65536) {
            check(!list && !blocks && space.cursor == limit);
            continue;
        }
        check(list && list->size == count && space.cursor == Space::capacity);
        check(blocks == length / 1024 + static_cast<unsigned>(length % 1024 >= 64));
        const auto items = static_cast<const TextItem*>(list->data);
        size_t start = 0;
        for (size_t i = 0; i < count; ++i) {
            auto end = input.find('/', start);
            check(std::string_view(items[i]) == std::string_view(input).substr(start, end - start));
            start = end + 1;
        }
        // Keep the output suffix exactly full and fail only after
        // earlier chunks have already written descriptors.
        space.cursor = limit;
        input.back() = static_cast<char>(0x80);
        check(!hp_local_split_ascii(&plan, arg, validate, &space) && space.cursor == limit);
    }
    space.cursor = 0;
    const auto raw = space.span(Layout::bytes, "a/b");
    const auto mark = space.cursor;
    check(!hp_local_split_ascii(&plan, raw, validate, &space) && space.cursor == mark);
}

template <unsigned N> void partitions() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    std::array<uint8_t, 6> shape{N, static_cast<uint8_t>(5u & ((1u << N) - 1)), 0, 255, 1, 128};
    auto search = [&](Word data) {
        blocks = 0;
        return object(hp_local_partition(data, scan_markers<N>, shape.data(), &space), Layout::indices);
    };
    for (size_t n : {0,   1,   15,  16,  17,   31,   32,   33,   63,    64,   65,
                     125, 127, 128, 129, 1023, 1024, 1025, 2049, 65535, 65536}) {
        space.cursor = 0;
        std::string input(n, 7);
        for (size_t k = 0; k < n; k += 55)
            input[k] = static_cast<char>(shape[2 + (k / 55) % N]);
        if (n)
            input.back() = static_cast<char>(255);
        auto data = space.span(Layout::bytes, input);
        const auto mark = space.cursor;
        const auto nodes = search(data);
        check(nodes && blocks == (n ? 1u : 0u));
        size_t total = 0;
        for (unsigned j = 0; j < N; ++j) {
            const auto& node = nodes[j];
            check(node.layout == ((j & 1) ? Layout::positions : Layout::indices));
            const auto items = static_cast<const uint32_t*>(node.data);
            size_t i = 0;
            for (size_t k = 0; k < n; ++k)
                if (static_cast<uint8_t>(input[k]) == shape[2 + j]) {
                    check(i < node.size && items[i] == k);
                    ++i;
                }
            check(node.size == i);
            total += i;
        }
        check(space.cursor == mark + N * sizeof(Node) + Space::extent<uint32_t>(std::max<size_t>(1, total)));
    }

    space.cursor = 0;
    std::string input(65537, 7);
    auto large = space.span(Layout::bytes, input);
    auto data = space.span(Layout::bytes, std::string_view(input).substr(0, 65536));
    const auto mark = space.cursor = Space::capacity - N * sizeof(Node) - 8;
    check(!search(large) && !blocks && space.cursor == mark);
    shape[BytePartition::count] = 17;
    check(!search(data) && !blocks && space.cursor == mark);
    shape[BytePartition::count] = N;
    check(search(data) && blocks == 64 && space.cursor == Space::capacity);
    space.cursor = mark;
    input[0] = 0;
    input[65535] = static_cast<char>(255);
    auto nodes = search(data);
    check(nodes && blocks == 128 && space.cursor == Space::capacity);
    check(nodes[0].size == 1 && *static_cast<const uint32_t*>(nodes[0].data) == 0);
    check(nodes[1].size == 1 && *static_cast<const uint32_t*>(nodes[1].data) == 65535);
    space.cursor = mark;
    input[32] = 0;
    check(!search(data) && blocks == 64 && space.cursor == mark);

    // Packing nearly all bytes first exhausts the gap below the mask
    // storage. Reusing the entire suffix must leave each group intact.
    space.cursor = 0;
    input.resize(4096);
    for (size_t i = 0; i < input.size(); ++i)
        input[i] = static_cast<char>(shape[2 + i % N]);
    data = space.span(Layout::bytes, input);
    space.cursor = Space::capacity - N * sizeof(Node) - input.size() * sizeof(uint32_t);
    nodes = search(data);
    check(nodes && blocks == 9 && space.cursor == Space::capacity);
    for (unsigned j = 0; j < N; ++j) {
        const auto count = (input.size() + N - 1 - j) / N;
        check(nodes[j].size == count);
        for (size_t i = 0; i < count; ++i)
            check(static_cast<const uint32_t*>(nodes[j].data)[i] == i * N + j);
    }
}

void shape_queries() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    auto bytes = space.span(Layout::bytes, "abc");
    ByteMatrix data{"abcdef", 3};
    auto matrix = space.put(Layout::byte_matrix, &data, 2);
    auto labels = form(Kind::integer, Shape{{"row", 2, {}}, {"column", 3, {}}});
    auto symbolic = form(Kind::integer, Shape{{"row", unknown, "n"}, {"column", 3, {}}});
    const auto here = space.cursor;
    for (auto value : {bytes, matrix, borrow(&labels), borrow(&symbolic)}) {
        check(hp_local_shape_rank(0, value, 0, nullptr) == number_word(value == bytes ? 1 : 2));
        check(hp_local_axis_count(0, value, 0, nullptr) == number_word(handle(value) ? 2 : 0));
    }
    check(hp_local_shape_rank(0, number_word(-8), 0, nullptr) == number_word(0));
    for (auto value : {matrix, borrow(&labels)}) {
        for (auto raw : {number_word(0), fixed_word(0), number_word(-2), byte_word(0), index_word(0)})
            check(hp_local_shape_item(raw, value, 0, &space) == number_word(2));
        for (auto raw : {number_word(1), fixed_word(-1), byte_word(1), index_word(1), wide_word(1)})
            check(hp_local_shape_item(raw, value, 0, &space) == number_word(3));
    }
    check(hp_local_shape_item(number_word(-1), bytes, 0, &space) == number_word(3));
    check(!hp_local_shape_item(number_word(1), borrow(&symbolic), 0, &space));
    check(space.cursor == here);
    // One descriptor fits, but building the label vector would fail.
    space.cursor = Space::capacity - sizeof(Node);
    auto last = hp_local_axis_item(number_word(-1), borrow(&symbolic), 0, &space);
    std::string_view text;
    check(text_span(last, text) && text == "column");
    check(!hp_local_axis_item(number_word(-1), borrow(&labels), 0, &space));
    check(hp_local_shape_item(number_word(-1), matrix, 0, &space) == number_word(3));
}

void vector_identity() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    std::array<uint32_t, 3> ids{0, 17, UINT32_MAX};
    std::array<Word, 3> values{number_word(0), number_word(17), number_word(UINT32_MAX)};
    const auto exact = space.put(Layout::integers, values.data(), 3);
    const auto positions = space.put(Layout::positions, ids.data(), 3);
    const auto indices = space.put(Layout::indices, ids.data(), 3);
    const auto bits = space.span(Layout::flags, std::string_view("\x01\x00\x01", 3));
    auto all =
        stored(Kind::integer, Numbers{Exact(0), Exact(17), Exact(int64_t(UINT32_MAX))}, vector_shape(3));
    auto typed = stored(Kind::u32, std::vector<uint32_t>(ids.begin(), ids.end()), vector_shape(3));
    auto flags = stored(Kind::flag, Flags{1, 0, 1}, vector_shape(3));
    auto named = all;
    named.shape.front().name = "item";
    const auto mark = space.cursor;
    unsigned i = 0;
    auto match = [&](Word a, Word b, Word expected) {
        ++i;
        if (same(a, b) != expected || same(b, a) != expected)
            throw std::runtime_error("vector identity case " + std::to_string(i));
    };
    match(exact, positions, yes);
    match(exact, indices, no);
    match(positions, indices, no);
    match(positions, borrow(&all), yes);
    match(exact, borrow(&all), yes);
    match(exact, borrow(&named), no);
    match(indices, borrow(&typed), yes);
    match(positions, borrow(&typed), no);
    match(indices, borrow(&all), no);
    match(bits, borrow(&flags), yes);
    match(bits, positions, no);
    ++ids[1];
    match(exact, positions, no);
    match(indices, borrow(&typed), no);
    match(positions, borrow(&all), no);
    check(space.cursor == mark);
}

void membership() {
    auto allocation = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = allocation.get();
    auto observe = [&](MemberUse use, Word data, Word keys) {
        return hp_local_member_query(data, keys, MemberQuery{use}.encode(), &space);
    };

    // Views keep the original spelling, including embedded zero bytes.
    // The repeated keys must contribute only one hit per input.
    std::array<std::string, 49> words;
    std::array<TextItem, 49> keys;
    for (size_t i = 0; i < words.size(); ++i) {
        words[i] = std::string("prefix\0", 7) + std::to_string(i % 41);
        check(keys[i].assign(words[i]));
    }
    std::array<TextItem, 153> values;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i % 3 == 2)
            check(values[i].assign("prefix"));
        else
            values[i] = keys[(i * 11) % keys.size()];
    }
    auto set = space.put(Layout::strings, keys.data(), keys.size());
    auto data = space.put(Layout::strings, values.data(), values.size());
    const auto mark = space.cursor;
    for (unsigned i = 0; i < 128; ++i) {
        check(observe(MemberUse::count, data, set) == number_word(102));
        check(observe(MemberUse::all, data, set) == no);
        check(observe(MemberUse::any, data, set) == yes);
        check(observe(MemberUse::odd, data, set) == no);
        check(space.cursor == mark);
    }
    auto hits = object(observe(MemberUse::positions, data, set), Layout::positions);
    check(hits && hits->size == 102);
    for (size_t i = 0; i < hits->size; ++i)
        check(static_cast<const uint32_t*>(hits->data)[i] == i + i / 2);
    // No spare room for the index, then enough for the index alone.
    for (const auto left : {size_t{8}, size_t{256}}) {
        space.cursor = Space::capacity - left;
        const auto cursor = space.cursor;
        check(!observe(MemberUse::indices, data, set) && space.cursor == cursor);
    }
    space.cursor = mark;
    std::string raw(65536, 'q');
    raw.back() = 'x';
    data = space.span(Layout::bytes, raw);
    set = space.span(Layout::bytes, "xx");
    space.cursor = Space::capacity - sizeof(Node) - 8;
    const auto limit = space.cursor;
    check(observe(MemberUse::count, data, set) == number_word(1) && space.cursor == limit);
    auto tail = object(observe(MemberUse::indices, data, set), Layout::indices);
    check(tail && tail->size == 1 && static_cast<const uint32_t*>(tail->data)[0] == 65535);
    space.cursor = limit;
    raw[0] = raw[1] = 'x';
    check(!observe(MemberUse::indices, data, set) && space.cursor == limit);
}
} // namespace

int main() try {
    bounds();
    enumeration();
    range_matches();
    segments();
    ascii_splits();
    membership();
    vector_identity();
    shape_queries();
    partitions<2>();
    partitions<3>();
    partitions<4>();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
