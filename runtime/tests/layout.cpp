#include "array/array.hpp"
#include "array/exact_line.hpp"
#include "common/product_norm.hpp"
#include "array/axes.hpp"
#include "array/binary.hpp"
#include "array/columns.hpp"
#include "core/algorithm.hpp"
#include "common/literal_index.hpp"
#include "values/entry.hpp"
#include "values/space.hpp"
#include "core/reduction.hpp"
#include "core/record_shape.hpp"
#include "core/packing.hpp"
#include "core/project_tile.hpp"
#include "core/columns.hpp"
#include "core/slice.hpp"
#include "core/text_output.hpp"
#include "core/byte_output.hpp"
#include "core/word_output.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <numeric>
#include <random>
#include <thread>

namespace hap::rt::transient {
extern "C" Word hp_local_select(Word, Word, const char*, Space*);
extern "C" Word hp_local_mapped_stream(Word, Word, ByteKernel, Space*);
}

namespace hap::rt {
extern "C" P hp_try_product_norm(P, P, norm::Code, Site, uint64_t);
extern "C" P hp_virtual_represent(P, P, P, Site);
extern "C" P hp_single_round(P, P, P, Site);
extern "C" P hp_scalar_rule_p(Native, P, P, Site, ScalarMethod);
extern "C" P hp_scalar_rule_pp(Native, P, P, Site, P, ScalarMethod);
extern "C" P hp_rule_p(Native, P, P, Site);
extern "C" P hp_extend(P, P, P, Site);
extern "C" P hp_extend_indexed(P, P, const LiteralIndex*, Site);
extern "C" P hp_overload(P, P, P, Site);
extern "C" P hp_consume_take(P, V*, P, Site);
extern "C" P hp_consume_drop(P, V*, P, Site);
extern "C" P hp_consume_join(V*, P, P, Site);
extern "C" P hp_consume_update(P, V*, P, Site);
extern "C" P hp_consume_update_at(P, V*, P, Site);
} // namespace hap::rt

using namespace hap;
using namespace hap::rt;
namespace {
size_t checks = 0;
void check(bool ok, const char* message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}
// Compare the staged inputs of each worker with row-major coordinates.
// Start and end inside runs, and reuse the same scratch block several times.
template <class T> void projection_buffers() {
    using Scratch = tile::Buffer<T>;
    for (size_t width : {1, 2, 3, 4, 5, 7, 8, 11, 15, 16, 17}) {
        const Shape frame{{"page", 5, {}}, {"row", 257, {}}, {"col", width, {}}};
        const auto n = volume(frame);
        for (auto mask = 0u; mask < 8; ++mask) {
            Shape axes;
            for (unsigned j = 0; j < 3; ++j)
                if (mask & (1u << j))
                    axes.push_back(frame[j]);
            V source{Kind::f32, axes, false, {}};
            const Projection input(&source, frame);
            const tile::Pattern pattern(&source, input, frame, n);
            if (mask == 5 && width > 1) {
                check(!pattern.copies, "gapped projection must stay strided");
                continue;
            }
            check(pattern.copies && pattern.cells == volume(axes), "regular projection missed");
            std::vector<T> values(pattern.cells);
            std::iota(values.begin(), values.end(), T{1});
            for (size_t start : {0, 1, 13, 257, 511}) {
                Scratch scratch;
                for (auto i = start; i < n;) {
                    const auto length = std::min(n - i, Scratch::capacity);
                    const auto* buffer = scratch.get(pattern, values.data(), i, length);
                    for (size_t j = 0; j < length; ++j) {
                        auto position = i + j;
                        size_t index = 0;
                        if (mask & 1)
                            index = position / (257 * width);
                        if (mask & 2)
                            index = index * 257 + position / width % 257;
                        if (mask & 4)
                            index = index * width + position % width;
                        check(buffer[j] == values[index], "incorrect staged named-axis input");
                    }
                    i += length;
                }
            }
        }
    }
}

V array(const Shape& shape) {
    Ints items(volume(shape));
    std::iota(items.begin(), items.end(), 0);
    return stored(Kind::i32, std::move(items), shape);
}

void narrowed_domains() {
    Scope scope;
    auto narrow = [](std::vector<int64_t> input) -> V {
        auto axes = vector_shape(input.size());
        auto x = stored(Kind::i64, std::move(input), std::move(axes));
        return field(pack_numbers(form(Kind::i32), x), "packed");
    };
    for (unsigned width = 1; width <= 31; ++width) {
        auto value = int64_t{1} << (width - 1);
        auto x = narrow({0, value, 0});
        check(x.payload->i32_upper() == (uint32_t{1} << width) - 1, "wrong column width");
        check(x.get<Ints>()[1] == value, "wrong narrowed cell");
        auto old = borrow_slice(x, 1, 2);
        auto a = integer(1);
        auto invalid = stored(Kind::i32, Ints{-1});
        auto updated = hp_consume_update_at(&a, &x, &invalid, "replace");
        check(updated->payload->i32_upper() == UINT32_MAX && updated->get<Ints>()[1] == -1,
              "a private edit inherited a stale width");
        check(borrowed(old)->owner->i32_upper() == (uint32_t{1} << width) - 1 &&
                  elements<int32_t>(old).front() == value,
              "a borrowed slice lost its original domain");
    }
    auto x = narrow({0, 3, 10});
    auto suffix = stored(Kind::i32, Ints{INT32_MAX}, vector_shape(1));
    auto joined = hp_consume_join(&x, &suffix, nullptr, "join");
    check(joined->payload->i32_upper() == UINT32_MAX && joined->get<Ints>().back() == INT32_MAX,
          "in-place append inherited a stale width");
    x = narrow({1, 2});
    x.write<Ints>()[0] = -9;
    check(x.payload->i32_upper() == UINT32_MAX, "mutable access retained a stale width");
    check(narrow({INT32_MIN, 0, INT32_MAX}).payload->i32_upper() == UINT32_MAX,
          "negative input received an unsigned width");
    {
        auto packed = narrow(std::vector<int64_t>(8192, 1));
        check(packed.payload->i32_upper() == 1, "pooled width missing");
    }
    check(word_output(Kind::i32, vector_shape(8192)).payload->i32_upper() == UINT32_MAX,
          "recycled words inherited a stale width");
}

// A method address belongs to the single, unconstrained equation
// which published it. Adding an overload cannot leak it to the result.
void extended_entries() {
    Scope scope;
    static constexpr char descriptor[] = {
        0, 0, 0, 0, char(ScalarEntry::columns), 1, char(loop::Element::integer), 0, 0, 3, 1, 0, 'n'};
    auto body = [](P, P, P b, Site) -> P { return b; };
    V pattern;
    auto first = hp_scalar_rule_p(body, nullptr, &pattern, "first", descriptor);
    auto next = hp_rule_p(body, nullptr, &pattern, "next");
    check(first->writable() && first->get<Closure>().columns == descriptor + 5, "sole monadic method");
    auto combined = hp_extend(first, next, nullptr, "extend");
    check(!combined->get<Closure>().columns && combined->get<Closure>()->rules.size() == 2,
          "extended rule retained a monadic entry");
    check(first->get<Closure>().columns == descriptor + 5 && first->get<Closure>()->rules.size() == 1,
          "adding a rule modified a published entry");
    auto last = hp_extend(combined, first, nullptr, "extend again");
    check(last == combined && !last->get<Closure>().columns && last->get<Closure>()->rules.size() == 3,
          "normal overload construction");
    auto dyad = hp_scalar_rule_pp(body, nullptr, &pattern, "pair", &pattern, descriptor);
    check(!dyad->get<Closure>().columns, "dyad published a monadic entry");
    auto typed = form(Kind::integer);
    auto constrained = hp_scalar_rule_p(body, nullptr, &typed, "declared", descriptor);
    check(!constrained->get<Closure>().columns, "constrained monad published an entry");
}

void bound_predicates() {
    using namespace transient;
    Scope scope;
    static constexpr ByteKernel test = [](const uint8_t* src, uint8_t* dst, size_t n) HAPANTA_CALL -> size_t {
        for (size_t i = 0; i < n; ++i)
            dst[i] = src[i] >= 128;
        return 0;
    };
    static constexpr ByteKernel other = [](const uint8_t*, uint8_t*, size_t) HAPANTA_CALL -> size_t { return 1; };
    const auto shape = ByteShape{ByteMode::predicate, 1, 1, 0}.encode();
    auto prepare = [&](unsigned variant) {
        auto owner = std::make_shared<Callable>();
        auto& r = owner->rules.emplace_back();
        r.rcell = true;
        r.right = form(Kind::u8);
        r.bytes = {test, shape};
        switch (variant) {
        case 0:
            break;
        case 1:
            r.dyad = true;
            break;
        case 2:
            r.rcell = false;
            break;
        case 3:
            r.right = form(Kind::integer);
            break;
        case 4:
            r.right = form(Kind::u8, vector_shape(1));
            break;
        case 5:
            r.effect = true;
            break;
        case 6:
            r.rform = true;
            break;
        case 7:
            r.literal = true;
            break;
        case 8:
            r.residual = true;
            break;
        case 9:
            r.returns = form(Kind::flag);
            break;
        case 10:
            r.bytes.kernel = nullptr;
            break;
        case 11:
            r.bytes.dimensions = ByteShape{ByteMode::value, 1, 1, 0}.encode();
            break;
        case 12:
            r.bytes.dimensions = ByteShape{ByteMode::predicate, 2, 1, 0}.encode();
            break;
        case 13:
            r.bytes.dimensions = ByteShape{ByteMode::predicate, 1, 2, 0}.encode();
            break;
        case 14:
            owner->prepare = [](Site) {};
            break;
        case 15:
            owner->rules.emplace_back();
            break;
        default:
            throw std::logic_error("unexpected byte rule");
        }
        Rule call;
        call.env = stored(Kind::any, Cells{stored(Kind::verb, Closure{std::move(owner)})});
        bind(call);
        return call;
    };
    auto backing = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = backing.get();
    std::string bytes(16385, '0');
    bytes[1] = static_cast<char>(200);
    auto input = space.span(Layout::bytes, std::string_view(bytes.data(), 2));
    auto empty = space.span(Layout::bytes, {});
    auto big = space.span(Layout::bytes, bytes);
    auto maximum = space.span(Layout::bytes, std::string_view(bytes.data(), 16384));
    auto owned = byte_vector("123");
    for (unsigned i = 0; i < 16; ++i) {
        auto rule = prepare(i);
        auto word = *reinterpret_cast<const Word*>(captured(rule));
        auto original = &rule.env.get<Cells>().front();
        check(handle(word) == original && !bound_method(word), "predicate changed the callable");
        check((bound(word) != nullptr) == (i == 0), "predicate capture eligibility");
        space.calls_left = 2;
        for (auto verb : {word, borrow(original)}) {
            auto reply = hp_local_mapped_stream(verb, input, test, &space);
            check(reply == (i ? 0 : input), "inconsistent predicate selector");
        }
        check(space.calls_left == (i ? 2u : 0u), "predicate charge");
    }
    auto rule = prepare(0);
    auto word = *reinterpret_cast<const Word*>(captured(rule));
    auto packed = space.cursor;
    space.calls_left = 2;
    check(!hp_local_mapped_stream(word, input, other, &space) &&
              !hp_local_mapped_stream(word, empty, test, &space) &&
              !hp_local_mapped_stream(word, big, test, &space) &&
              !hp_local_mapped_stream(word, number_word(47), test, &space) &&
              !hp_local_mapped_stream(wildcard, input, test, &space) && space.calls_left == 2,
          "invalid mapped stream charged a call");
    space.depth = call_depth_limit;
    check(!hp_local_mapped_stream(word, input, test, &space) && space.calls_left == 2, "predicate depth");
    --space.depth;
    check(hp_local_mapped_stream(word, maximum, test, &space) == maximum &&
              hp_local_mapped_stream(word, borrow(&owned), test, &space) == borrow(&owned) &&
              !hp_local_mapped_stream(word, input, test, &space) && !space.calls_left &&
              space.cursor == packed,
          "mapped stream acceptance");
    space.calls_left = 1;
    auto answer = hp_local_call(word, 0, input, &space);
    auto flags = object(answer, Layout::flags);
    check(flags && contents(*flags) == std::string_view("\0\1", 2) && !space.calls_left,
          "a predicate still has its ordinary vector dispatch");
}

void indexed_entries() {
    Scope scope;
    struct Index {
        LiteralIndex header;
        uint16_t slots[4];
        uint64_t answers[2];
    };
    static_assert(offsetof(Index, slots) == sizeof(LiteralIndex));
    static_assert(offsetof(Index, answers) == sizeof(LiteralIndex) + sizeof(Index::slots));
    constexpr Index index{{uint64_t{1} << 59, 2, 3, 62, 1, LiteralIndex::results, 0},
                          {1, 2, 0, 0},
                          {transient::number_word(83), transient::number_word(17)}};
    auto body = [](P, P, P b, Site) -> P { return b; };
    auto literal = [&](int n) {
        auto key = integer(n);
        return hp_rule_p(body, nullptr, &key, "literal");
    };
    auto first = literal(0), next = literal(1);
    auto joined = hp_extend_indexed(first, next, &index.header, "extend");
    auto& family = *joined->get<Closure>();
    using namespace transient;
    check(family.literals == &index.header && indexed_literal(family, number_word(1)) == &family.rules[1] &&
              !indexed_literal(family, number_word(5)),
          "literal index missed or accepted an unrelated key");
    // A body that would decline makes accidental method entries visible.
    for (auto& rule : family.rules)
        rule.value_method = [](Word, Word, Word, Space*) -> Word { return 0; };
    Space space{};
    space.calls_left = 2;
    auto run = [&](int n) { return hp_local_call(borrow(joined), 0, number_word(n), &space); };
    check(run(1) == number_word(17) && run(0) == number_word(83) && space.calls_left == 0 && !run(1) &&
              !space.cursor && !space.depth,
          "indexed result skipped the call budget");
    space.calls_left = 2;
    space.depth = call_depth_limit;
    check(!run(1) && space.calls_left == 2, "indexed result skipped the depth limit");
    space.depth = 0;
    check(!run(5) && space.calls_left == 1, "indexed result used an unconfirmed key");
    auto extra = literal(2);
    auto persistent = hp_overload(joined, extra, nullptr, "copy");
    check(!persistent->get<Closure>()->literals && family.literals == &index.header,
          "copied family shared stale index");
    {
        auto alias = *joined;
        auto grown = hp_extend(joined, extra, nullptr, "cow");
        check(grown != joined && !grown->get<Closure>()->literals &&
                  alias.get<Closure>()->literals == &index.header,
              "extending a shared verb changed its prior index");
    }
    auto grown = hp_extend(joined, extra, nullptr, "last");
    check(grown == joined && !family.literals && family.rules.size() == 3,
          "extended verb retained its index");
}

void shared_column_ports() {
    // Each entry is (slot, base, field size, element+rank, name).
    constexpr char word = char(64 + uint8_t(loop::Element::i32));
    constexpr char parameter = char(loop::Element::integer);
    static constexpr char spec[] = {2, parameter, 0, 0, 3, 1, word, 'a', 1, 3, 1, parameter, 'n'};
    static constexpr char alternate[] = {2, parameter, 0, 0, 3, 1, word, 'b', 1, 3, 1, parameter, 'n'};
    static int calls = 0;
    auto read = [](const loop::Frame* data, int64_t* value) HAPANTA_CALL {
        ++calls;
        const auto i = data->ports[1].value;
        const auto& src = data->ports[0];
        if (i < 0 || i >= src.value)
            return false;
        *value = static_cast<const int32_t*>(src.data)[size_t(i)];
        return true;
    };
    auto words = [](int v) { return stored(Kind::i32, Ints{v, v + 1}, vector_shape(2)); };
    V x = record({{"a", words(7)}, {"b", words(39)}, {"n", integer(0)}});
    IntegerSlot answer{};
    auto apply = [&](const V& argument, const char* descriptor = nullptr) {
        return columns::invoke(read, descriptor ? descriptor : spec, argument.payload, argument.get<Fields>(), answer);
    };
    check(apply(x) && apply(x) && answer.value == 7 && calls == 2, "repeated column application");
    check(apply(x, alternate) && answer.value == 39, "changed method on the same record");
    check(x.writable(), "a projection must not retain its argument");
    x.write<Fields>()["n"] = integer(1);
    check(apply(x, alternate) && answer.value == 40, "mutated scalar parameter");
    x.write<Fields>()["b"] = words(-13);
    check(apply(x, alternate) && answer.value == -12, "replaced column owner");
    V damaged = record({{"b", words(500)}, {"n", text("invalid")}});
    check(!apply(damaged, alternate) && apply(x, alternate) && answer.value == -12,
          "partial projection must discard cached ports");
    x.write<Fields>()["n"] = integer(2);
    check(!apply(x) && !apply(x), "every invocation must recheck the loop bounds");
    auto owner = std::weak_ptr<Storage>(x.payload);
    x = {};
    check(owner.expired(), "last projection must release the record");
    for (int i = 0; i < 128; ++i) {
        auto y = record({{"a", words(i)}, {"n", integer(1)}});
        check(apply(y) && answer.value == i + 1, "record lifetime or address reuse");
    }
}
void product_observations() {
    Scope scope;
    static_assert(norm::use_gram(24, 1, 24));
    static_assert(!norm::use_gram(23, 1, 24));
    static_assert(!norm::use_gram(64, 0, 64));
    static_assert(!norm::use_gram(4096, 4096, 4096));
    auto matrix = [](size_t rows, size_t columns) {
        Doubles values(rows * columns);
        std::iota(values.begin(), values.end(), 1.);
        return stored(Kind::f64, std::move(values), {{"", rows, {}}, {"", columns, {}}});
    };
    auto x = matrix(67, 5), y = matrix(5, 87);
    auto inspect = [](const norm::Frame* data) HAPANTA_CALL -> uint64_t {
        check(data->layout == norm::Layout::gram, "short contraction did not select Gram pairs");
        check(data->rows == 80 && data->depth == 5 && data->columns == 96, "Gram shape");
        check(data->b == data->a + 5 * 80, "Gram panel boundary");
        for (size_t j = 0; j < 5; ++j) {
            for (size_t i = 0; i < 80; ++i)
                check(data->left[j * 80 + i] == (i < 67 ? double(i * 5 + j + 1) : 0.), "Gram transpose");
            for (size_t i = 0; i < 96; ++i)
                check(data->right[j * 96 + i] == (i < 87 ? double(j * 87 + i + 1) : 0.), "Gram padding");
        }
        return 251;
    };
    const auto* exact = hp_try_product_norm(&x, &y, inspect, "test", norm::as_integer);
    check(exact && index(*exact) == 251, "Gram result form");
    x = matrix(13, 11);
    y = matrix(11, 23);
    auto tiles = [](const norm::Frame* data) HAPANTA_CALL -> uint64_t {
        check(data->layout == norm::Layout::tiles, "square shape selected Gram pairs");
        check(data->rows == 16 && data->depth == 16 && data->columns == 24, "tile shape");
        return 40;
    };
    auto* out = hp_try_product_norm(&x, &y, tiles, "test", 0);
    check(out && out->get<Doubles>().at(0) == 40., "tile result form");
    x.shape[0].name = "rows";
    x.shape[1].name = "items";
    check(!hp_try_product_norm(&x, &y, inspect, "test", 0), "named axes");
}
void compact_columns() {
    static_assert(noexcept(std::declval<const Storage&>().get_if<Closure>()));
    static_assert(noexcept(std::declval<const Storage&>().get_if<Fields>()));
    static_assert(!noexcept(std::declval<const Storage&>().get_if<Ints>()));
    // The logical type and the wire representation survive widening,
    // a nonzero slice offset and the last use of a private buffer.
    for (auto last : {int64_t(0), int64_t(127), int64_t(255), int64_t(256), int64_t(32767), int64_t(65535),
                      int64_t(65536), int64_t(-1), int64_t(INT32_MAX)}) {
        Scope scope;
        constexpr size_t n = 4171;
        std::vector<int64_t> input(n);
        for (size_t j = 0; j < n; ++j)
            input[j] = int64_t(j % 29);
        input.back() = last;
        auto raw = stored(Kind::i64, std::move(input), vector_shape(n));
        auto column = field(pack_numbers(form(Kind::i32), raw), "packed");
        const auto lane = last < 0 || last > UINT16_MAX ? 0u : last > UINT8_MAX ? 2u : 1u;
        auto& store = *column.payload;
        check(column.kind == Kind::i32 && column.size() == n, "incorrect logical size");
        check(!store.get_if<Bytes>() && !store.get_if<std::vector<uint16_t>>() && !store.get_if<Closure>() &&
                  !store.get_if<Fields>(),
              "logical i32 exposed a different storage type");
        check(bool(store.compact_data(1)) == (lane == 1) && bool(store.compact_data(2)) == (lane == 2),
              "wrong physical width");
        if (lane == 1)
            check(static_cast<const uint8_t*>(store.compact_data(1))[n - 1] == last, "lost final byte");
        if (lane == 2)
            check(static_cast<const uint16_t*>(store.compact_data(2))[n - 1] == last, "lost final word");
        auto view = borrow_slice(column, 27, n);
        if (lane) {
            // Validate physical width and byte displacement before any
            // widening reader runs, then exercise the declined retry.
            auto inspect = [](const void* meta, const void* input, void* output, size_t count) HAPANTA_CALL -> uint64_t {
                auto width = static_cast<const ReductionInput*>(meta)->width;
                int32_t first = width == 1   ? static_cast<const uint8_t*>(input)[0]
                                : width == 2 ? static_cast<const uint16_t*>(input)[0]
                                             : -1;
                check(first == 27 && count == n - 27, "wrong compact slice");
                *static_cast<int32_t*>(output) = int32_t(width);
                return 0;
            };
            int32_t selected = 0;
            check(reduce_i32(inspect, view, &selected, n - 27) && selected == int32_t(lane),
                  "widened compact sum");
        }
        std::array<const int32_t*, 6> reads{};
        {
            std::vector<std::jthread> workers;
            for (size_t i = 0; i < reads.size(); ++i)
                workers.emplace_back([&, i] {
                    reads[i] = i % 2 ? elements<int32_t>(view).data() - 27 : column.get<Ints>().data();
                });
        }
        for (auto* row : reads)
            check(row == reads.front() && row[n - 1] == last && row[27] == 27,
                  "concurrent expansion changed the input");
        if (lane) {
            auto retry = [](const void* meta, const void* input, void* output, size_t count) HAPANTA_CALL -> uint64_t {
                auto* calls = static_cast<int32_t*>(output);
                ++*calls;
                if (static_cast<const ReductionInput*>(meta)->width != 4)
                    return 1;
                check(count == n - 27 && static_cast<const int32_t*>(input)[0] == 27, "wrong widened slice");
                return 0;
            };
            int32_t calls = 0;
            check(reduce_i32(retry, view, &calls, n - 27) && calls == 2, "failed full-width retry");
        }
        auto copy = V{Kind::i32, column.shape, false, std::make_shared<Storage>(store)};
        copy.write<Ints>()[1] = -99;
        check(copy.payload->i32_upper() == UINT32_MAX && !copy.payload->compact_data(1) &&
                  !copy.payload->compact_data(2) && copy.get<Ints>()[1] == -99 && column.get<Ints>()[1] == 1,
              "an edit leaked into encoded storage");
        view = {};
        column.write<Ints>().back() = -37;
        check(column.get<Ints>().back() == -37 && !column.payload->compact_data(lane),
              "a private edit left frozen cells visible");
    }
    for (size_t n : {4095, 4096}) {
        std::vector<uint32_t> input(n, 255);
        input[1] = 192;
        auto source = stored(Kind::u32, std::move(input), vector_shape(n));
        auto value = field(pack_numbers(form(Kind::i32), source), "packed");
        check(bool(value.payload->compact_data(1)) == (n >= 4096), "wrong packing boundary");
    }
}

void scaled_sums() {
    // Exercise the runtime proof independently of the emitted loop.
    // The test body supplies its own four partial sums and peaks.
    auto sample = +[](const line::Frame* f, line::Partial* value) HAPANTA_CALL {
        check(f->width == 8 && f->count == 64 && f->right_scale == 8 && f->left_scale == 4,
              "scale prediction or bulk count");
        *value = {};
        auto a = static_cast<const double*>(f->right);
        auto b = static_cast<const double*>(f->left);
        for (size_t j = 0; j < f->count; ++j) {
            double x = a[j] * f->right_scale, y = b[j] * f->left_scale;
            if (x != double(int64_t(x)) || y != double(int64_t(y)))
                return false;
            const size_t k = j % 4;
            value->right_peak[k] = std::max(value->right_peak[k], x < 0 ? -x : x);
            value->left_peak[k] = std::max(value->left_peak[k], y < 0 ? -y : y);
            value->sum[k] += x * y;
        }
        return true;
    };
    for (size_t n = 64; n < 68; ++n) {
        Doubles a(n, -0.375), b(n, 0.25);
        auto result = lines::attempt<double>(b, a, sample);
        check(result && *result == -3.0 * double(n) / 32.0, "missing or rounded certificate");
        a[19] = 0.0625;
        check(!lines::attempt<double>(b, a, sample), "accepted fractional lane");
        a[19] = double(uint64_t{1} << 49);
        check(!lines::attempt<double>(b, a, sample), "accepted excessive peak");
    }
    const double limit = double(uint64_t{1} << 47);
    check(lines::fits(limit, 1, 64) && !lines::fits(limit + 1, 1, 64), "binary64 integer limit");
    check(!lines::fits(1, 0, 64) && !lines::fits(0, 1, 64), "lost signed zero");
}

void index_limits() {
    Scope scope;
    const auto target = form(Kind::i32);
    constexpr size_t limit = size_t(INT32_MAX) + 1;
    auto length = natural(limit);
    auto packed = field(*hp_virtual_represent(&target, &length, nullptr, "indices"), "packed");
    const auto line = progression(packed);
    check(line && line->count == limit && line->at(INT32_MAX) == INT32_MAX &&
              packed.payload->i32_upper() == INT32_MAX,
          "last signed index");
    auto total = hp_single_round(nullptr, &packed, nullptr, "sum");
    check(total->get<Numbers>().front().n.signed64() == int64_t(INT32_MAX) * int64_t(limit) / 2,
          "largest i32 index sum");
    auto product = hp_single_round(&packed, &packed, nullptr, "product");
    Integer n = Integer::natural(limit);
    check(product->get<Numbers>().front().n == divide(n * (n - 1) * (n + n - 1), 6).first,
          "largest i32 index dot product");
    auto larger = natural(limit + 1);
    auto failure = hp_virtual_represent(&target, &larger, nullptr, "indices");
    check(count(field(*failure, "mismatch")) == limit, "first unrepresentable i32 index");
}

void progressions() {
    Scope scope;
    auto packed = [](std::vector<int64_t> input) -> V {
        auto axes = vector_shape(input.size());
        auto x = stored(Kind::i64, std::move(input), std::move(axes));
        return field(pack_numbers(form(Kind::i32), x), "packed");
    };
    for (auto [head, step] : std::initializer_list<std::pair<int32_t, int32_t>>{
             {INT32_MIN, 1}, {INT32_MAX, -1}, {-122, 18}, {131, -1}, {-17, 0}, {0, 0}, {25, 1}}) {
        for (auto n : {size_t(63), size_t(64), size_t(65), size_t(4097)}) {
            std::vector<int64_t> input(n);
            for (size_t i = 0; i < n; ++i)
                input[i] = head + int64_t(step) * int64_t(i);
            auto value = packed(input);
            check(bool(progression(value)) == (n >= Storage::progression_min), "range packing boundary");
            if (n < Storage::progression_min)
                continue;
            const auto peak = std::max(input.front(), input.back());
            const auto expected = std::min(input.front(), input.back()) < 0
                                      ? UINT32_MAX
                                      : (uint32_t{1} << std::bit_width(uint32_t(peak) | 1)) - 1;
            check(value.payload->i32_upper() == expected, "range bounds");
            auto part = borrow_slice(value, 3, n - 4);
            auto middle = borrow_slice(part, 7, n - 8);
            auto line = progression(middle);
            check(line && line->first == input[10] && line->step == step && line->count == n - 15 &&
                      line->at(line->count - 1) == input[n - 6],
                  "range slice");
            check(!progression(borrow_slice(value, 5, 5)), "empty range marked present");
            auto cells = elements<int32_t>(part);
            check(std::equal(cells.begin(), cells.end(), input.begin() + 3), "range expansion");
            check(progression(value).has_value(), "read destroyed range");
            auto copy = V{Kind::i32, value.shape, false, std::make_shared<Storage>(*value.payload)};
            copy.write<Ints>()[0] = 99;
            check(!progression(copy) && copy.payload->i32_upper() == UINT32_MAX &&
                      copy.get<Ints>()[0] == 99 && value.get<Ints>()[0] == head,
                  "range detachment");
            input[n - 3] += step < 0 ? 1 : -1;
            auto changed = packed(input);
            check(!progression(changed) && changed.get<Ints>()[n - 3] == input[n - 3],
                  "range interior change");
        }
    }
    std::vector<uint64_t> huge(75);
    std::iota(huge.begin(), huge.end(), 0);
    huge[70] |= uint64_t{1} << 32;
    check(!Storage::compact_i32<uint64_t>(huge), "range truncated an unsigned cell");
    std::vector<int64_t> negative(81, -7);
    negative[44] -= int64_t{1} << 32;
    check(!Storage::compact_i32<int64_t>(negative), "range truncated a signed cell");
}

void updated_buffers() {
    Scope scope;
    auto view = [](V selector) {
        return stored(Kind::view, Cells{record({{"name", text("")}, {"index", std::move(selector)}})});
    };
    auto target = array(vector_shape(10));
    auto range_view = view(range(2, 5));
    auto replacement = stored(Kind::i32, Ints{20, 21, 22}, vector_shape(3));
    const auto* address = target.get<Ints>().data();
    const auto changed = hp_consume_update(&range_view, &target, &replacement, "update");
    check(changed->get<Ints>().data() == address &&
              changed->get<Ints>() == Ints{0, 1, 20, 21, 22, 5, 6, 7, 8, 9},
          "private slice update");
    auto shared = *changed;
    auto single = view(integer(-1));
    auto value = stored(Kind::i32, Ints{88});
    const auto copy = hp_consume_update(&single, &shared, &value, "update");
    check(copy->get<Ints>().data() != address && copy->get<Ints>().back() == 88 &&
              changed->get<Ints>().back() == 9,
          "shared update keeps its snapshot");

    auto direct = array(vector_shape(5));
    const auto* original = direct.get<Ints>().data();
    const auto end = integer(-1);
    auto last = hp_consume_update_at(&end, &direct, &value, "update");
    check(last->get<Ints>().data() == original && last->get<Ints>().back() == 88,
          "private direct indexed update");

    auto owner = array(vector_shape(5));
    auto pinned = borrow_slice(owner, 2, 4);
    auto middle = view(integer(3));
    const auto edited = hp_consume_update(&middle, &owner, &value, "update");
    check(edited->get<Ints>()[3] == 88 && elements<int32_t>(pinned)[1] == 3,
          "input view pins storage during update");

    auto nested = tag("buffer", array(vector_shape(10)));
    const auto* old = nested.get<Fields>().at("buffer").get<Ints>().data();
    auto path = stored(Kind::view, Cells{tag("name", text("buffer")), single.get<Cells>().front()});
    const auto result = hp_consume_update(&path, &nested, &value, "update");
    const auto& buffer = result->get<Fields>().at("buffer").get<Ints>();
    check(buffer.data() == old && buffer.back() == 88, "nested private field transfer");

    auto unsafe = array(vector_shape(5));
    auto repeated = view(stored(Kind::integer, Numbers{Exact(3), Exact(1), Exact(3)}, vector_shape(3)));
    try {
        hp_consume_update(&repeated, &unsafe, &replacement, "update");
        throw std::runtime_error("repeated destination accepted");
    } catch (const Fault& e) {
        check(std::string_view(e.what()).find("repeated destination") != std::string_view::npos &&
                  unsafe.get<Ints>() == Ints{0, 1, 2, 3, 4},
              "failed scatter leaves data untouched");
    }
}

void generated_bytes() {
    auto make = [](Kind k, uint8_t value) {
        auto result = byte_output(k, vector_shape(65536));
        auto& bytes = result.write<Bytes>();
        std::fill(bytes.begin(), bytes.end(), value);
        return result;
    };
    auto first = make(Kind::u8, 47);
    const auto address = first.get<Bytes>().data();
    auto view = borrow_slice(first, 100, 200);
    first = {};
    auto other = make(Kind::u8, 48);
    check(elements<uint8_t>(view)[50] == 47 && other.get<Bytes>().data() != address,
          "generated byte view protects storage");
    view = {};
    auto flags = make(Kind::flag, 1);
    check(flags.get<Bytes>().data() == address && flags.get<Bytes>().front() == 1 &&
              other.get<Bytes>().back() == 48,
          "recycle a released byte buffer for flags");
    auto transfer = make(Kind::u8, 99);
    std::thread thread([x = std::move(transfer)]() mutable { x = {}; });
    thread.join();
    auto retained = flags;
    flags = {};
    auto next = make(Kind::u8, 37);
    check(next.get<Bytes>().data() != address && retained.get<Flags>().back() == 1,
          "another owner keeps its result across thread release");
}

void generated_numeric_arrays() {
    auto first = word_output(Kind::f64, vector_shape(32768));
    std::ranges::fill(first.write<Doubles>(), 2.5);
    auto view = borrow_slice(first, 10, 20);
    const auto address = first.get<Doubles>().data();
    first = {};
    auto other = word_output(Kind::f64, vector_shape(32768));
    std::ranges::fill(other.write<Doubles>(), 7.0);
    check(elements<double>(view)[5] == 2.5 && other.get<Doubles>().data() != address,
          "fixed-width word view retains the previous frame");
    view = {};
    auto next = word_output(Kind::f64, vector_shape(32768));
    check(next.get<Doubles>().data() == address, "recycle a numeric allocation");
    std::ranges::fill(next.write<Doubles>(), -1.25);
    std::thread release([x = std::move(next)]() mutable { x = {}; });
    release.join();
    // An earlier result may survive a change of destination type.
    auto signed_words = word_output(Kind::i32, vector_shape(32768));
    std::ranges::fill(signed_words.write<Ints>(), -12);
    signed_words = {};
    auto floats = word_output(Kind::f32, vector_shape(32768));
    std::ranges::fill(floats.write<Singles>(), 0.5f);
    check(other.get<Doubles>().front() == 7.0 && floats.get<Singles>().back() == 0.5f,
          "changing word type must preserve other owners");
}

void generated_words() {
    const auto make = [](uint8_t item) {
        return generate_text(65536, [=](uint8_t* data) -> size_t {
            std::fill_n(data, 65536, item);
            return 65536;
        });
    };
    auto first = make('a');
    auto view = borrow_utf8(first);
    auto address = reinterpret_cast<uintptr_t>(string(first).data());
    first = {};
    auto other = make('b');
    check(byte_view(view) == std::string(65536, 'a'), "generated text pinned by byte view");
    view = {};
    auto next = make('c');
    check(reinterpret_cast<uintptr_t>(string(next).data()) == address, "reuse unreferenced output");
    check(string(other) == std::string(65536, 'b') && string(next) == std::string(65536, 'c'),
          "independent generated results");
    auto failed = generate_text(65536, [](uint8_t*) { return std::string::npos; });
    check(!failed.payload, "failed producer published text");
}

void borrowed_buffers() {
    auto owner = stored(Kind::i32, Ints{0, 1, 2, 3, 4, 5, 6, 7, 8, 9}, {{"", 5, {}}, {"", 2, {}}});
    const auto* expected = owner.get<Ints>().data();
    const auto tail = borrow_slice(owner, 1, 5);
    auto middle = borrow_slice(tail, 1, 3);
    check(elements<int32_t>(middle).data() == expected + 4 && middle.size() == 4, "flatten nested slice");
    check(!owner.writable() && !middle.writable(), "immutable range and base");
    check(borrowed(middle)->owner == owner.payload, "direct reference to owner");
    check(!borrowed(borrow_slice(middle, 2, 2)), "empty range releases backing array");
    check(slice_item(middle, 2).get<Ints>()[0] == 6, "borrowed cell index");
    auto copy = materialize(middle);
    check(copy.writable() && copy.get<Ints>() == Ints{4, 5, 6, 7}, "materialized range");
    copy.write<Ints>()[1] = -1;
    check(elements<int32_t>(middle)[1] == 5, "copy cannot change original");
    auto only = borrow_slice(stored(Kind::u8, Bytes{1, 2, 3, 4}, vector_shape(4)), 1, 3);
    check(elements<uint8_t>(only).front() == 2 && elements<uint8_t>(only).back() == 3,
          "source temporary must outlive a borrow");
    check(input_data(only) == elements<uint8_t>(only).data(), "kernel pointer");
    for (const auto& contents : {std::string("short"), std::string(4096, 'x') + "π"}) {
        auto word = text(contents);
        auto bytes = borrow_utf8(word);
        check(input_data(bytes) == string(word).data(), "UTF-8 view must reference text storage");
        check(!bytes.writable() && !word.writable(), "immutable UTF-8 input");
        auto span = borrow_slice(bytes, 1, contents.size() - 1);
        auto expected_bytes = contents.substr(1, contents.size() - 2);
        check(byte_view(span) == expected_bytes && input_data(span) == string(word).data() + 1,
              "UTF-8 byte offset inside the original text");
        auto data = materialize(span);
        check(data.writable() && byte_view(data) == expected_bytes, "owned UTF-8 byte vector");
        auto last = slice_item(span, span.size() - 1);
        check(last.get<Bytes>().front() == static_cast<uint8_t>(expected_bytes.back()),
              "byte at end of view");
    }
    auto retained = borrow_utf8(text("λ"));
    check(byte_view(retained) == "λ", "borrowed UTF-8 bytes outlive a temporary");
}

// Crossing a row-count threshold must not force a record producer to
// run twice. Borrow complete matching columns. Row-backed text views
// still decline if the current transient region is exhausted.
void transient_columns() {
    using namespace transient;
    auto scratch = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = scratch.get();
    for (size_t n : {0, 1, 64, 65, 128, 4096}) {
        auto axes = vector_shape(n);
        auto counts = stored(Kind::i32, Ints(n, 37), axes);
        auto names = stored(Kind::text, Strings(n, "value"), axes);
        auto rows = column_records({{"count", counts}, {"name", names}});
        const auto& data = rows.get<Columns>().values;
        for (auto key : {"count", "name"})
            check(handle(transient::column(rows, key, space)) == &data.at(key),
                  "project the stored column without a copy");
        check(space.cursor == 0 && !transient::column(rows, "unknown", space),
              "failed column lookup allocated scratch storage");
        rows.shape[0].name = "item";
        check(!transient::column(rows, "name", space), "preserve named axes in general projection");
    }
    const auto item = record({{"name", text("value")}});
    auto rows = stored(Kind::record, Cells(129, item), vector_shape(129), element_form(item));
    auto view = object(transient::column(rows, "name", space), Layout::strings);
    check(view && view->size == 129, "text column above the old row ceiling");
    const auto words = static_cast<const TextItem*>(view->data);
    check(std::string_view(words[128]) == "value", "read the final text view");
    auto items = reinterpret_cast<Word>(view) | object_tag;
    for (const size_t n : {0, 127, 129, 130}) {
        auto marks = stored(Kind::flag, Flags(n, 1), vector_shape(n));
        auto answer = hp_local_select(items, borrow(&marks), "", &space);
        if (n == 129) {
            const auto v = object(answer, Layout::strings);
            check(v && v->size == n, "keep every text view through a mask");
        } else
            check(!answer, "mismatched mask bypassed the checked selection");
    }
    auto empty = stored(Kind::flag, Flags(129, 0), vector_shape(129));
    auto none = object(hp_local_select(items, borrow(&empty), "", &space), Layout::strings);
    check(none && !none->size, "empty selection retains its text type");
    space.cursor = Space::capacity;
    check(!hp_local_select(items, borrow(&empty), "", &space), "full text selection falls back");
    check(!transient::column(rows, "name", space), "oversized column falls back");
}

void record_buffers() {
    const auto shape = vector_shape(6);
    auto ids = stored(Kind::i32, Ints{1, 2, 3, 4, 5, 6}, shape);
    auto prices = stored(Kind::u8, Bytes{20, 19, 18, 17, 16, 15}, shape);
    auto rows = column_records({{"price", prices}, {"id", ids}});
    check(columnar(rows), "column representation");
    check(field(rows, "price").payload == prices.payload, "original column storage");
    check(!prices.writable() && !ids.writable(), "shared inputs must be immutable");
    auto zipped = mix_records(record({{"price", prices}, {"id", ids}}));
    auto unzipped = mix_records(zipped);
    check(columnar(zipped) && field(unzipped, "price").payload == prices.payload &&
              field(unzipped, "id").payload == ids.payload,
          "record mix copied a dense column");
    auto reverse = slice(rows, 0, 0, 6, true);
    auto g = select_cells(rows, vector_shape(3), {3, 4, 3});
    check(columnar(reverse) && columnar(g), "columnar permutation");
    check(field(reverse, "price").get<Bytes>() == Bytes{15, 16, 17, 18, 19, 20}, "permutation values");
    check(field(g, "id").get<Ints>() == Ints{4, 5, 4}, "gather values");
    auto pair = mix_records(record({{"left", rows}, {"right", reverse}}));
    check(columnar(pair) && field(pair, "left").payload == rows.payload &&
              field(pair, "right").payload == reverse.payload,
          "nested row buffers must be shared");
    auto permuted = select_cells(pair, vector_shape(3), {3, 4, 3});
    check(columnar(permuted) && identical(field(permuted, "left"), g), "nested column gather");
    check(identical(field(cell(pair, 1), "right"), cell(reverse, 1)), "nested column row");
    auto none = slice(pair, 0, 0, 0);
    check(columnar(none) && identical(element_form(none), element_form(pair)) &&
              identical(field(none, "left"), slice(rows, 0, 0, 0)),
          "empty nested column form");
    auto grid = rows;
    grid.shape = {{"r", 2, {}}, {"c", 3, {}}};
    auto mapped = field(grid, "id");
    check(mapped.payload == ids.payload && mapped.shape == grid.shape, "reshape borrows the payload");
    auto flipped = transpose(grid);
    check(columnar(flipped) && identical(field(flipped, "id"), transpose(mapped)),
          "transposed record columns");
    check(identical(transpose(flipped), grid), "equivalent reshaped column layouts");
    auto empty = slice(rows, 0, 0, 0);
    check(columnar(empty) && !empty.size() && identical(element_form(empty), element_form(rows)),
          "empty record layout");
    Cells values;
    for (size_t i = 0; i < rows.size(); ++i)
        values.push_back(record({{"id", cell(ids, i)}, {"price", cell(prices, i)}}));
    auto ordinary = assemble(values, shape);
    check(identical(rows, ordinary) && identical(ordinary, rows), "record equality across layouts");
    auto joined = concatenate(rows, ordinary, vector_shape(12), 1);
    check(columnar(joined) && identical(slice(joined, 0, 6, 12), rows), "mixed layout concatenation");
    auto borrowed =
        field(column_records({{"item", stored(Kind::u8, Bytes{12, 34}, vector_shape(2))}}), "item");
    check(borrowed.writable() && borrowed.get<Bytes>().back() == 34, "projection outlives record handle");

    bool rejected = false;
    try {
        (void)column_records({{"amount", prices}, {"id", integer(1)}});
    } catch (const std::logic_error&) {
        rejected = true;
    }
    check(rejected, "mismatched columns accepted");
}

// The allocating thread may exit first. Keep weak owners for more
// records than fit in a reuse bin, release half on a second thread,
// and reuse the same field names while the other half stay live.
void transferred_records() {
    constexpr size_t count = 513;
    std::vector<V> rows(count);
    std::vector<std::weak_ptr<Storage>> observed(count);
    auto make = [](size_t n) {
        return record({{"name", text("row " + std::to_string(n))}, {"value", natural(n)}});
    };
    std::thread producer([&] {
        for (size_t i = 0; i < count; ++i) {
            rows[i] = make(i);
            observed[i] = rows[i].payload;
        }
    });
    producer.join();
    std::thread replace([&] {
        for (size_t i = 0; i < count; i += 2)
            rows[i] = make(i + count);
    });
    replace.join();
    for (size_t i = 0; i < count; ++i) {
        const auto expected = i % 2 ? i : i + count;
        check(identical(rows[i], make(expected)), "transferred record storage changed");
        check(observed[i].expired() == (i % 2 == 0), "transferred record owner lifetime");
        if (i % 2)
            check(observed[i].lock() == rows[i].payload, "recycled a live record owner");
    }
    rows.clear();
    for (auto& weak : observed)
        check(weak.expired(), "record cache retained a destroyed value");
    std::thread release([&] {
        rows.push_back(make(count));
        observed.clear();
    });
    release.join();
    check(identical(rows.front(), make(count)), "record expired when releasing weak owners");
}

void transferred_buffers() {
    Scope scope;
    auto two = integer(2), negative = integer(-2);
    Shape full{{"row", 4, {}}, {"column", 2, {}}};
    Shape half{{"row", 2, {}}, {"column", 2, {}}};
    auto data = array(full);
    const auto address = data.get<Ints>().data();
    const auto trimmed = hp_consume_drop(&negative, &data, nullptr, "trim");
    check(trimmed->shape == half && trimmed->get<Ints>().data() == address, "private trim copied");
    auto prefix = std::move(arena.values.back());
    auto suffix = array(half);
    const auto padded = hp_consume_join(&prefix, &suffix, nullptr, "append");
    check(padded->shape == full && padded->get<Ints>().data() == address, "spare capacity lost");
    check(padded->get<Ints>() == Ints{0, 1, 2, 3, 0, 1, 2, 3}, "row append");

    data = array(full);
    auto alias = data;
    const auto retained = hp_consume_take(&two, &data, nullptr, "shared trim");
    check(retained->shape == half && retained->get<Ints>().data() != alias.get<Ints>().data(),
          "alias reused");
    check(alias.get<Ints>() == Ints{0, 1, 2, 3, 4, 5, 6, 7}, "live alias changed");
    const auto back = hp_consume_take(&negative, &data, nullptr, "suffix");
    check(back->get<Ints>() == Ints{4, 5, 6, 7}, "suffix selection");
    auto wide = array(vector_shape(10000));
    const auto small = hp_consume_take(&two, &wide, nullptr, "retained capacity");
    check(small->get<Ints>().capacity() < 64, "tiny result retained large buffer");
}

// Compare with independent row-major coordinates, including masked,
// duplicate, negative and scalar selectors on inner dimensions.
void gather(const V& a, size_t axis, size_t inner) {
    const auto& input = a.get<Ints>();
    const auto width = a.shape[axis].length;
    auto verify = [&](const V& key, const std::vector<size_t>& indices, bool scalar) {
        const auto result = select(a, key, a.shape[axis].name);
        const auto& values = result.get<Ints>();
        auto shape = a.shape;
        if (scalar)
            shape.erase(shape.begin() + static_cast<ptrdiff_t>(axis));
        else
            shape[axis].length = indices.size();
        check(result.shape == shape && values.size() == volume(shape), "gather dimensions");
        for (size_t i = 0; i < values.size(); ++i) {
            const size_t block = i / inner;
            const size_t at = indices[block % indices.size()];
            const size_t pos = (block / indices.size() * width + at) * inner + i % inner;
            check(values[i] == input[pos], "gather row ordering");
        }
    };
    if (width) {
        verify(integer(-1), {width - 1}, true);
        const auto keys = stored(Kind::integer, Numbers{Exact(-1), Exact(0), Exact(-1)}, vector_shape(3));
        verify(keys, {width - 1, 0, width - 1}, false);
    }
    Flags flags(width);
    std::vector<size_t> positions;
    for (size_t i = 0; i < width; ++i)
        if (i % 3 != 1) {
            flags[i] = 1;
            positions.push_back(i);
        }
    verify(stored(Kind::flag, std::move(flags), Shape{a.shape[axis]}), positions, false);
}

// Build expected positions by decomposing the row-major linear index.
// This does not share the tiled or carry-based loops under test.
void permutation_storage() {
    V a = stored(Kind::i32, Ints{1, 2, 3, 4, 5, 6}, Shape{{"a", 2, {}}, {"b", 1, {}}, {"c", 3, {}}});
    const auto one = permute(a, {1, 0, 2});
    check(one.payload == a.payload && one.shape[0].name == "b", "unit axis required a copy");
    const auto inverse = permute(one, {1, 0, 2});
    check(identical(inverse, a) && inverse.payload == a.payload, "inverse metadata operation");
    auto empty = a;
    empty.shape = {{"", 0, {}}, {"", size_t{1} << 55, {}}, {"", size_t{1} << 50, {}}};
    empty.payload = allocate(form(Kind::i32), empty.shape).payload;
    auto moved = permute(empty, {2, 0, 1});
    check(moved.payload == empty.payload && moved.shape[1].length == 0, "zero volume permutation");
}

void test(const Shape& shape) {
    const auto a = array(shape);
    const auto rank = shape.size();
    const auto& input = a.get<Ints>();
    const auto flipped = transpose(a);
    const auto& transposed = flipped.get<Ints>();
    check(flipped.shape == Shape(shape.rbegin(), shape.rend()), "reversed dimensions");
    check(transposed.size() == input.size(), "transpose size");
    for (size_t i = 0; i < input.size(); ++i) {
        size_t pos = 0, remain = i;
        for (size_t j = rank; j-- > 0;) {
            const auto n = shape[j].length;
            pos = pos * n + remain % n;
            remain /= n;
        }
        check(transposed[pos] == input[i], "transpose coordinates");
    }
    check(identical(transpose(flipped), a), "transpose twice");
    if (rank == 0)
        return;
    if (shape[0].length) {
        const auto shift = shape[0].length / 2;
        const auto shifted = rotate(a, shift);
        const auto& result = shifted.get<Ints>();
        check(shifted.shape == shape && result.size() == input.size(), "rotation size");
        for (size_t i = 0; i < input.size(); ++i)
            check(result[i] == input[(i + shift * (input.size() / shape[0].length)) % input.size()],
                  "rotation");
    }
    for (size_t j = 0; j < rank; ++j) {
        const auto width = shape[j].length;
        size_t inner = 1;
        for (size_t k = j + 1; k < rank; ++k)
            inner *= shape[k].length;
        gather(a, j, inner);
        const size_t lo = width / 3, hi = width - width / 5;
        auto dims = shape;
        dims[j].length = hi - lo;
        for (bool reverse : {true, false}) {
            const auto selected = slice(a, j, lo, hi, reverse);
            const auto& data = selected.get<Ints>();
            check(selected.shape == dims && data.size() == volume(dims), "slice shape");
            for (size_t i = 0; i < data.size(); ++i) {
                size_t block = i / inner;
                size_t axis = block % (hi - lo) + lo;
                if (reverse)
                    axis = width - 1 - axis;
                const auto expected = (block / (hi - lo) * width + axis) * inner + i % inner;
                check(data[i] == input[expected], "slice row ordering");
            }
        }
        if (rank != 2 || width == 0 || !input.size())
            continue;
        auto sums = reduce(Reduction::fold, Math::add, nullptr, a, shape[j].name, "sum", true);
        const auto& data = sums.get<Ints>();
        check(sums.shape == Shape{shape[1 - j]}, "transpose fold axis");
        for (size_t i = 0; i < data.size(); ++i) {
            int32_t sum = 0;
            for (size_t t = 0; t < width; ++t)
                sum += input[j == 0 ? t * data.size() + i : i * width + t];
            check(sum == data[i], "matrix row sums");
        }
    }
}
} // namespace
void scalar_storage() {
    auto points = stored(Kind::u32, Characters{0, 0x3bb, 0x1f34e, 0x10ffff}, vector_shape(4));
    auto letters = decode_text(form(Kind::character), points);
    auto again = decode_text(form(Kind::u32), letters);
    check(points.payload == letters.payload && again.payload == points.payload,
          "character buffers should share storage");
    check(!letters.writable() && !again.writable(), "writable alias of character storage");
    check(sizeof(Characters::value_type) == 4 && letters.get<Characters>()[1] == 0x3bb, "packed characters");
    auto text_value = decode_text(form(Kind::text), letters);
    check(identical(letters, decode_text(form(Kind::character), text_value)), "Unicode round trip");
}

int main() try {
    transferred_records();
    scalar_storage();
    permutation_storage();
    transferred_buffers();
    transient_columns();
    record_buffers();
    borrowed_buffers();
    generated_words();
    generated_bytes();
    generated_numeric_arrays();
    narrowed_domains();
    extended_entries();
    bound_predicates();
    indexed_entries();
    shared_column_ports();
    compact_columns();
    progressions();
    index_limits();
    scaled_sums();
    product_observations();
    updated_buffers();
    projection_buffers<float>();
    projection_buffers<double>();
    size_t arrays = 0;
    test({});
    for (size_t r : {0, 1, 2, 7, 8, 15, 16, 17, 31, 32, 33, 64, 127, 129, 257})
        for (size_t c : {0, 1, 2, 7, 8, 15, 16, 17, 31, 32, 33, 64, 127, 129, 257}) {
            test({{"row", r, {}}, {"col", c, {}}});
            ++arrays;
        }
    std::mt19937 rng(76132);
    for (size_t rank = 1; rank <= 7; ++rank) {
        for (unsigned i = 0; i < 80; ++i) {
            Shape axes;
            for (size_t j = 0; j < rank; ++j)
                axes.push_back({std::string("axis") + std::to_string(j), rng() % 5 + (i % 3 != 0), {}});
            test(axes);
            ++arrays;
        }
    }
    // A signaling NaN payload, opposite zeros and an infinity survive a
    // pure permutation without going through floating-point arithmetic.
    const std::uint32_t pattern[]{0x7f801234, 0, 0x80000000, 0x7f800000, 0x3f800000, 0x7fc05678};
    Singles values;
    for (auto v : pattern)
        values.push_back(std::bit_cast<float>(v));
    auto x = stored(Kind::f32, std::move(values), {{"", 3, {}}, {"", 2, {}}});
    const auto y = transpose(x);
    for (size_t i = 0; i < 6; ++i)
        check(std::bit_cast<uint32_t>(y.get<Singles>()[i]) == pattern[(i % 3) * 2 + i / 3], "float bits");
    const auto keys = stored(Kind::integer, Numbers{Exact(2), Exact(0), Exact(2)}, vector_shape(3));
    const auto rows = select(x, keys);
    for (size_t i = 0; i < 6; ++i)
        check(std::bit_cast<uint32_t>(rows.get<Singles>()[i]) == pattern[(i / 2 == 1 ? 0 : 4) + i % 2],
              "gather float bits");
    std::cout << arrays + 1 << " layouts and " << checks << " independent structural checks passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
