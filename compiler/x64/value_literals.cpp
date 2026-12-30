#include "x64/value_literals.hpp"
#include "common/value_ordinal.hpp"
#include "common/recovery_cost.hpp"
#include <algorithm>
#include <cstring>

namespace hap::x64::value_code {
using namespace ir;
using namespace rt::transient;
using K = Arg::Kind;
namespace {
template <class T> T load(const char* at) {
    T value;
    std::memcpy(&value, at, sizeof(T));
    return value;
}
} // namespace

std::optional<TextEntries> text_entries(const Step& literal) {
    const auto& raw = literal.args[0].text;
    const auto n = literal.args[1].bits;
    if (!n || n > literal_limit || raw.size() < literal_header)
        return {};
    TextEntries entries{};
    auto data = std::string_view(raw).substr(literal_header);
    for (size_t i = 0; i < n; ++i) {
        if (data.size() < sizeof(size_t))
            return {};
        const auto size = load<size_t>(data.data());
        data.remove_prefix(sizeof(size_t));
        if (size > data.size())
            return {};
        entries[i] = data.substr(0, size);
        data.remove_prefix(size);
    }
    if (!data.empty())
        return {};
    return entries;
}

Step sequence(const Instruction& op) {
    const auto& raw = op.args[0].text;
    if (raw.size() <= literal_header || raw.size() > UINT32_MAX || raw.front() != 1 ||
        op.args[1].bits != raw.size())
        return Step{};
    const auto n = load<size_t>(raw.data() + 1);
    const auto size = raw.size() - literal_header;
    const auto& type = op.args[2].text;
    if (type == "u8" && size == n) {
        auto step = Step("literal", op);
        step.args = {Arg::str(raw.substr(literal_header)), Arg::imm(size), Arg::imm(1)};
        return step;
    }
    if (!n || n > literal_limit)
        return Step{};
    Layout layout;
    if (type == "ℤ" && size == n * sizeof(int64_t)) {
        for (size_t i = 0; i < n; ++i)
            if (!number_word(load<int64_t>(raw.data() + literal_header + i * sizeof(int64_t))))
                return Step{};
        layout = Layout::integers;
    } else if (type == "u32" && size == n * sizeof(uint32_t))
        layout = Layout::indices;
    else if (type == "flag" && size == n &&
             std::all_of(raw.begin() + literal_header, raw.end(), [](unsigned char bit) { return bit <= 1; }))
        layout = Layout::flags;
    else if (type == "text")
        layout = Layout::strings;
    else
        return Step{};
    auto step = Step(Step::Mode::vector_literal, op);
    step.args = {op.args[0], Arg::imm(n)};
    step.literal = static_cast<Word>(layout);
    if (layout == Layout::strings && !text_entries(step))
        return Step{};
    return step;
}

// Store one read-only descriptor followed by its aligned payload.
// Text descriptors address the existing length-delimited spellings.
// The loader relocates each pointer with the rest of the local image.
std::string LiteralPool::vector(obj::Image& image, const Step& step) {
    static_assert(sizeof(Node) == 16 && offsetof(Node, data) == 8);
    const auto& raw = step.args[0].text;
    const auto n = static_cast<uint32_t>(step.args[1].bits);
    const auto layout = static_cast<Layout>(step.literal);
    const auto source = image.string(raw);
    auto [place, fresh] = arrays.try_emplace(std::make_pair(layout, source));
    if (!fresh)
        return place->second;
    auto& symbol = place->second;
    symbol = "$literal_vector_" + std::to_string(arrays.size());
    auto& bytes = image[obj::Area::data].bytes;
    while (bytes.size() % alignof(Node))
        bytes.push_back(0);
    image.define(symbol, obj::Area::data);
    auto node = [&](Layout kind, uint32_t size, const std::string& data, uint32_t offset) {
        obj::put32(bytes, static_cast<uint32_t>(kind));
        obj::put32(bytes, size);
        image.reference(obj::Area::data, data, obj::Fixup::address64, offset);
    };
    node(layout, n, symbol, sizeof(Node));
    if (layout == Layout::strings) {
        const auto words = text_entries(step).value();
        for (size_t i = 0; i < n; ++i) {
            auto word = words[i];
            node(Layout::text, obj::checked(word.size()), source, obj::checked(word.data() - raw.data()));
        }
    } else if (layout == Layout::integers) {
        for (size_t i = 0; i < n; ++i)
            obj::put64(bytes, number_word(load<int64_t>(raw.data() + literal_header + i * sizeof(int64_t))));
    } else if (layout == Layout::indices || layout == Layout::flags) {
        bytes.insert(bytes.end(), raw.begin() + literal_header, raw.end());
    } else
        throw std::logic_error("unexpected literal vector layout");
    return symbol;
}

namespace {
// Bracket ordinals allow negative offsets from the end. Unknown
// indices and out-of-range literals keep the original selection.
std::optional<size_t> ordinal(Word key, size_t size) {
    int64_t value;
    if (!bracket_ordinal(key, value))
        return {};
    if (value < 0)
        value += static_cast<int64_t>(size);
    if (static_cast<size_t>(value) >= size)
        return {};
    return static_cast<size_t>(value);
}

struct Literal {
    Word word = 0;
    const Step* source = nullptr;
    Layout layout = Layout::bytes;
    size_t size = 0;
};

// Every entry in a literal flag vector has a canonical single-byte
// encoding. Inspect only unseeded, unlabelled scalar observations.
Word flag_observation(const Step& step, const Literal& v) {
    if (!v.source || v.layout != Layout::flags || !v.size || step.args[0].kind != K::null)
        return 0;
    const auto& axis = step.args[2];
    if (axis.kind != K::null && (axis.kind != K::string || !axis.text.empty()))
        return 0;
    const auto& op = step.helper;
    if (op != "hp_local_fold_and" && op != "hp_local_fold_or" && op != "hp_local_fold_xor" &&
        op != "hp_local_where_count")
        return 0;
    const auto raw = std::string_view(v.source->args[0].text).substr(literal_header);
    const auto n = static_cast<size_t>(std::ranges::count(raw, char{1}));
    if (op == "hp_local_where_count")
        return number_word(n);
    if (op == "hp_local_fold_and")
        return truth_word(n == v.size);
    if (op == "hp_local_fold_or")
        return truth_word(n != 0);
    return truth_word((n & 1) != 0);
}

} // namespace

void LiteralPool::literal_address(Step& step, std::string name, size_t offset) {
    auto address = Arg::addr(std::move(name));
    address.bits = object_tag + offset;
    step = Step{};
    step.args = {std::move(address)};
    step.mode = Step::Mode::alias;
    step.recovery = RecoveryCost::leaf().packed();
}

// Observe the packed bytes before replacing literals with addresses.
// Look through aliases only. Each contributing array is a rank-one
// value with fixed extent and no axis or shape variables.
unsigned LiteralPool::observations(obj::Image& image, const Function& fn, Steps& steps) {
    if (std::ranges::none_of(steps, [](const Step& step) {
            return step.mode == Step::Mode::vector_literal ||
                   (step.helper == "hp_local_literal" && step.args[2].bits);
        }))
        return 0;
    std::vector<Literal> known(fn.values + 1);
    auto fact = [&](const Arg& arg) {
        if (arg.kind == K::value)
            return known.at(arg.id());
        return Literal{arg.kind == K::immediate ? arg.bits : Word{0}};
    };
    unsigned folded = 0;
    for (size_t i = 0; i < steps.size(); ++i) {
        auto& step = steps[i];
        const auto id = fn.code[i].result;
        if (!id)
            continue;
        auto& entry = known.at(id);
        if (step.mode == Step::Mode::constant)
            entry.word = step.literal;
        else if (step.mode == Step::Mode::alias)
            entry = fact(step.args[0]);
        else if (step.mode == Step::Mode::vector_literal)
            entry = {0, &step, static_cast<Layout>(step.literal), step.args[1].bits};
        else if (step.mode == Step::Mode::invoke && !step.continuation) {
            const auto& args = step.args;
            if (step.helper == "hp_local_literal" && args[2].bits &&
                args[0].text.size() <= 64 - sizeof(Node)) {
                entry = {0, &step, Layout::bytes, args[0].text.size()};
                continue;
            }
            if (step.helper == "hp_local_same" || step.helper == "hp_local_different") {
                const auto a = fact(args[0]), b = fact(args[1]);
                // Literal encodings are canonical within a layout. Identical
                // spellings in different layouts still have different types.
                if (a.source && b.source) {
                    const bool equal = a.layout == b.layout && a.size == b.size &&
                                       a.source->args[0].text == b.source->args[0].text;
                    entry.word = truth_word(equal == (step.helper == "hp_local_same"));
                    step = Step(entry.word);
                    ++folded;
                }
                continue;
            }
            if (auto result = flag_observation(step, fact(args[1]))) {
                entry.word = result;
                step = Step(result);
                ++folded;
                continue;
            }
            if (step.helper == "hp_local_length") {
                auto v = fact(args[1]);
                if (v.source) {
                    entry.word = number_word(v.size);
                    step = Step(entry.word);
                    ++folded;
                }
                continue;
            }
            if (step.helper != "hp_local_select" ||
                (args[2].kind != K::null && (args[2].kind != K::string || !args[2].text.empty())))
                continue;
            auto v = fact(args[0]);
            if (!v.source || !v.size)
                continue;
            auto key = fact(args[1]).word;
            if (!key) {
                step.guarded = {Guarded::literal_element, static_cast<uint8_t>(v.size),
                                static_cast<uint8_t>(v.layout)};
                continue;
            }
            const auto index = ordinal(key, v.size);
            if (!index)
                continue;
            const auto& raw = v.source->args[0].text;
            if (v.layout == Layout::strings)
                literal_address(step, vector(image, *v.source), sizeof(Node) * (1 + *index));
            else {
                if (v.layout == Layout::bytes)
                    entry.word = byte_word(static_cast<uint8_t>(raw[*index]));
                else if (v.layout == Layout::flags)
                    entry.word = truth_word(raw[literal_header + *index] != 0);
                else if (v.layout == Layout::integers)
                    entry.word =
                        number_word(load<int64_t>(raw.data() + literal_header + sizeof(int64_t) * *index));
                else
                    entry.word =
                        index_word(load<uint32_t>(raw.data() + literal_header + sizeof(uint32_t) * *index));
                step = Step(entry.word);
            }
            ++folded;
        }
    }
    return folded;
}

// Keep short immutable spans directly in read-only object data.
// The ordinary entry owns large literals. Restrict duplicates to
// the range interned by Image::constant across the whole program.
LiteralPool::Stats LiteralPool::collect(obj::Image& image, const Function& fn, Steps& steps) {
    std::vector<Guarded> pooled(fn.values + 1);
    std::vector<Word> forms(fn.values + 1);
    Stats stats;
    stats.folded = observations(image, fn, steps);
    auto save = [&](Step& step, Layout layout, uint32_t n, const auto& payload) {
        obj::Bytes bytes;
        obj::put32(bytes, static_cast<uint32_t>(layout));
        obj::put32(bytes, n);
        obj::put64(bytes, 0);
        bytes.insert(bytes.end(), payload.begin(), payload.end());
        literal_address(step, image.constant(bytes, alignof(Node)));
    };
    for (size_t i = 0; i < steps.size(); ++i) {
        auto& step = steps[i];
        if (step.mode == Step::Mode::vector_literal) {
            literal_address(step, vector(image, step));
            ++stats.vectors;
            continue;
        }
        // A single anonymous, variable dimension with a primitive
        // element has no length expression and no name to resolve.
        if (step.mode == Step::Mode::constant && primitive_form(step.literal))
            forms.at(fn.code[i].result) = step.literal;
        if (step.helper == "hp_local_dimension" && step.args[0].kind == K::value &&
            step.args[1].kind == K::null && step.args[2].kind == K::string &&
            (step.args[2].text.empty() || step.args[2].text == ":")) {
            if (auto element = forms.at(step.args[0].id())) {
                obj::Bytes payload;
                obj::put64(payload, element);
                save(step, Layout::vector_form, 1, payload);
                ++stats.dimensions;
                continue;
            }
        }
        if (step.helper == "hp_local_same" || step.helper == "hp_local_different") {
            // Both are symmetric. Keep the known descriptor on the
            // right so the emitter can read its inline data directly.
            for (auto side : {1, 0}) {
                auto& input = step.args[side];
                if (input.kind != K::value || pooled.at(input.id()).kind != Guarded::spelling)
                    continue;
                step.guarded = pooled[input.id()];
                step.guarded.condition = step.helper == "hp_local_same" ? 0x94 : 0x95;
                if (!side)
                    std::swap(step.args[0], step.args[1]);
                break;
            }
        }
        if (step.helper != "hp_local_literal")
            continue;
        const auto& text = step.args[0].text;
        if (text.size() > 64 - sizeof(Node))
            continue;
        const auto layout = step.args[2].bits ? Layout::bytes : Layout::text;
        if (text.size() <= 16)
            pooled.at(fn.code[i].result) = {Guarded::spelling, static_cast<uint8_t>(text.size()),
                                            static_cast<uint8_t>(layout)};
        save(step, layout, static_cast<uint32_t>(text.size()), text);
    }
    stats.records = pool_records(image, fn, steps);
    return stats;
}
} // namespace hap::x64::value_code
