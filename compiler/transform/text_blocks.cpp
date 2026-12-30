#include "transform/optimize.hpp"
#include "common/result_tags.hpp"
#include "common/text_blocks.hpp"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <cstdlib>
#include <set>

namespace hap::transform {
namespace {
using namespace ir;

// Prove a stream layout for every non-empty length, not just for
// examples. For each possible remainder the input has k*q+t bytes,
// q >= 0 and 1 <= t <= k. A complete row grid has q+1 rows. Every
// dimension we accept is an affine function of that same unknown q.
enum class Part {
    none,
    number,
    ratio,
    flag,
    condition,
    verb,
    literal,
    input,
    length,
    pair,
    axes,
    matrix,
    encoded,
    flat,
    decoded,
    word
};
struct Fact {
    Part kind;
    int factor = 0, offset = 0;
    std::string bytes;
    std::string_view success;
    Fact(Part k = Part::none, int a = 0, int b = 0, std::string s = {}, std::string_view label = {})
        : kind(k), factor(a), offset(b), bytes(std::move(s)), success(label) {}
    bool constant() const {
        return kind == Part::number && factor == 0;
    }
};

class Proof {
    const ByteMap& map;
    int k, t;
    std::vector<Fact> facts;
    std::string pad;
    Fact bytes_literal(const Instruction& op) const {
        const auto& s = op.args[0].text;
        if (op.target == "hp_text" && op.args[1].bits == 2 && s.size() <= 64)
            return {Part::literal, 0, 0, s};
        if (op.target == "hp_array_literal" && op.args[2].text == "u8" && s.size() >= 9 && s.size() <= 73 &&
            s[0] == 1) {
            uint64_t n;
            std::memcpy(&n, s.data() + 1, sizeof(n));
            if (n == s.size() - 9)
                return {Part::literal, 0, 0, s.substr(9)};
        }
        return {};
    }
    const Fact& get(const Arg& arg) const {
        return facts.at(arg.kind == Arg::Kind::value ? arg.id() : 0);
    }
    Fact derive(const Instruction& op) {
        const auto& name = op.target;
        const auto& a = get(op.args[0]);
        const auto& b = get(op.args[1]);
        using enum Part;
        if (name == "hp_field" && op.args[0].id() == 1)
            return verb;
        if (name == "hp_number" && op.args[2].text == "ℤ") {
            int value;
            const auto& s = op.args[1].text;
            auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), value);
            if (error == std::errc{} && end == s.data() + s.size() && value >= 0 && value <= 64)
                return {number, 0, value};
        }
        if (name == "hp_length" && b.kind == input)
            return {number, k, t + int(b.bytes.size())};
        if (name == "hp_equal" && a.kind == number && b.kind == number) {
            int slope = a.factor - b.factor, base = a.offset - b.offset;
            if (!slope)
                return {flag, 0, base == 0};
            if ((slope > 0 && base > 0) || (slope < 0 && base < 0))
                return flag;
        }
        if (name == "hp_guard" && a.kind == flag)
            return {condition, 0, a.offset};
        if (name == "hp_neg" && b.kind == number)
            return {number, -b.factor, -b.offset};
        if (name == "hp_residue" && a.constant() && a.offset > 0 && b.kind == number &&
            b.factor % a.offset == 0)
            return {number, 0, (b.offset % a.offset + a.offset) % a.offset};
        if (name == "hp_div" && a.kind == number && b.constant() && b.offset > 0 &&
            a.factor % b.offset == 0 && a.offset % b.offset == 0)
            return {ratio, a.factor / b.offset, a.offset / b.offset};
        if (name == "hp_floor" && b.kind == ratio)
            return {number, b.factor, b.offset};

        if (name == "hp_take" && a.constant() && b.kind == Part::literal &&
            std::abs(a.offset) <= int(b.bytes.size())) {
            auto n = static_cast<size_t>(std::abs(a.offset));
            return {Part::literal, 0, 0, b.bytes.substr(a.offset < 0 ? b.bytes.size() - n : 0, n)};
        }
        if (name == "hp_join" && (a.kind == input || a.kind == flat) && b.kind == Part::literal &&
            a.bytes.size() + b.bytes.size() <= 64)
            return {a.kind, 0, a.offset, a.bytes + b.bytes};
        if (name == "hp_push") {
            if (op.args[0].kind == Arg::Kind::null && b.kind == number && b.factor == 1 && b.offset == 1)
                return length;
            if (a.kind == length && b.constant() && b.offset == k)
                return pair;
        }
        if (name == "hp_stack" && a.kind == pair && op.args[1].bits == 1)
            return axes;
        if (name == "hp_reshape" && a.kind == axes && b.kind == input && t + int(b.bytes.size()) == k)
            return {matrix, 0, 0, b.bytes};
        if ((name == "hp_byte_rank" || name == "hp_ascii_rank") && a.kind == verb && b.kind == matrix &&
            op.args[2].text == map.symbol) {
            pad = b.bytes;
            if (name == "hp_byte_rank")
                return encoded;
            if (op.args[5].kind == Arg::Kind::immediate && !op.args[5].bits)
                return {decoded, 0, 0, {}, ResultTags(op.args[3].text).success};
        }
        if (name == "hp_ravel" && b.kind == encoded)
            return flat;
        if (name == "hp_drop" && a.constant() && a.offset <= 0 && b.kind == flat && b.bytes.empty() &&
            b.offset - a.offset <= int(map.widths.size()))
            return {flat, 0, b.offset - a.offset};
        if (name == "hp_utf8" && b.kind == flat)
            return {decoded, 0, b.offset, b.bytes, ResultTags(op.args[2].text).success};
        if (a.kind == decoded && op.args[2].text == a.success) {
            if (name == "hp_tagged")
                return {condition, 0, 1};
            if (name == "hp_expect_tag" || name == "hp_field")
                return {word, 0, a.offset, a.bytes};
        }
        return bytes_literal(op);
    }

  public:
    Proof(const Function& f, const ByteMap& m, unsigned last)
        : map(m), k(int(m.input_bytes)), t(int(last)), facts(f.values + 1) {
        facts[3] = Part::input;
    }
    bool prove(const Function& f, char* row) {
        std::string skip;
        for (auto& op : f.code) {
            if (!skip.empty()) {
                if (op.action == Action::label && op.target == skip)
                    skip.clear();
                continue;
            }
            if (op.action == Action::call) {
                auto fact = derive(op);
                if (fact.kind == Part::none)
                    return false;
                facts[op.result] = std::move(fact);
                continue;
            }
            const auto& value = get(op.args[0]);
            if (op.action == Action::jump_unless && value.kind == Part::condition && !value.offset) {
                skip = op.target;
                continue;
            }
            if (op.action == Action::exit_unless && value.kind == Part::condition && value.offset)
                continue;
            if (op.action != Action::finish || value.kind != Part::word ||
                value.bytes.size() > map.widths.size() || pad.size() != unsigned(k - t))
                return false;
            pad.copy(row + t, pad.size());
            row[k] = static_cast<char>(value.offset);
            row[k + 1] = static_cast<char>(value.bytes.size());
            value.bytes.copy(row + k + 2, value.bytes.size());
            return true;
        }
        return false;
    }
};

void specialize(Function& f, const ByteMap& map, const Arg& location) {
    TextBlocks layout{ByteShape::read(map.dimensions())};
    std::string table(layout.size(), '\0');
    for (unsigned r = 0; r < map.input_bytes; ++r) {
        Proof proof(f, map, r ? r : map.input_bytes);
        if (!proof.prove(f, table.data() + layout.stride() * r))
            return;
    }
    if (!layout.valid(table))
        return;
    // A non-null result exits immediately. A different dynamic form or
    // an empty input takes the exact original path, including every check.
    auto answer = ++f.values;
    Instruction fast{Action::call,
                     answer,
                     "hp_block_text",
                     {Arg::value(3), Arg::addr(map.symbol), Arg::str(std::move(table)), location,
                      Arg::imm(map.dimensions())}};
    Instruction done{Action::exit_if, 0, {}, {Arg::value(answer), Arg::value(answer)}};
    f.code.insert(f.code.begin(), {std::move(fast), std::move(done)});
}
} // namespace

void text_blocks(ir::Program& program) {
    std::set<std::string, std::less<>> monads;
    for (auto& f : program.functions)
        for (auto& op : f.code)
            if (op.target == "hp_rule_c" || op.target == "hp_rule_p")
                monads.insert(op.args[0].text);
    for (auto& f : program.functions) {
        if (!monads.contains(f.symbol))
            continue;
        const Instruction* rank = nullptr;
        for (auto& op : f.code)
            if (op.target == "hp_byte_rank" || op.target == "hp_ascii_rank") {
                if (rank) {
                    rank = nullptr;
                    break;
                }
                rank = &op;
            }
        if (!rank)
            continue;
        auto map = std::ranges::find(program.byte_maps, rank->args[2].text, &ByteMap::symbol);
        if (map == program.byte_maps.end() || !map->ascii_fields())
            continue;
        auto before = f.values;
        specialize(f, *map, rank->args[3]);
        if (f.values != before)
            program.notes.push_back(f.title + "  verified block encoding for every input length");
    }
}
} // namespace hap::transform
