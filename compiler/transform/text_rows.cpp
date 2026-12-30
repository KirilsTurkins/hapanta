#include "ir/specialization.hpp"
#include "transform/optimize.hpp"

#include <charconv>
#include <map>
#include <optional>
#include <set>

namespace hap::transform {
namespace {
using namespace ir;
using Bodies = std::map<std::string, const Function*>;
Id value(const Instruction& op, size_t i) {
    return op.args[i].kind == Arg::Kind::value ? op.args[i].id() : 0;
}

// A plain dyad that converts its arguments to UTF-8, cuts at the
// delimiter and decodes each box. The checks remain in the cold path.
bool splitting(const Function& f, const Bodies& bodies) {
    if (f.parameters != Function::Parameters::binary || f.code.size() > 32)
        return false;
    enum class Part { unknown, sep, word, text, divider, input, boxes, words };
    using enum Part;
    std::vector<Part> v(f.values + 1);
    v[2] = sep;
    v[3] = word;
    for (const auto& op : f.code) {
        const auto a = v[value(op, 0)], b = v[value(op, 1)];
        if (op.action == Action::finish)
            return a == words;
        if (op.action != Action::call)
            return false;
        auto& dst = v[op.result];
        const auto& t = op.target;
        if (t == "hp_field" && value(op, 0) == 1)
            continue;
        if (t == "hp_form" && op.args[0].text == "text")
            dst = text;
        else if (t == "hp_check" && (a == sep || a == word) && b == text)
            dst = a;
        else if (t == "hp_pack_bytes" && !value(op, 0) && (b == sep || b == word))
            dst = b == sep ? divider : input;
        else if (t == "hp_cut" && a == divider && b == input)
            dst = boxes;
        else if (t == "hp_each" && b == boxes && !value(op, 0) && f.segment_maps.contains(op.result) &&
                 opens_text(*bodies.at(f.segment_maps.at(op.result))))
            dst = words;
        else
            return false;
    }
    return false;
}

enum class Part { none, word, bytes, number, length, range, point, list, slice, form, set, condition, text };
struct Fact {
    Part tag = Part::none;
    unsigned lo = 0, hi = 0;
    RowGuard test{};
    std::string bytes;
    std::vector<RowPiece> pieces;
    Fact(Part kind = Part::none, unsigned begin = 0, unsigned end = 0) : tag(kind), lo(begin), hi(end) {}
    bool empty_text() const {
        return tag == Part::text && pieces.size() == 1 && pieces[0].kind == RowPiece::Kind::literal &&
               pieces[0].data.empty();
    }
};

class Project {
    RowTransform plan;
    std::vector<Fact> slots;
    unsigned checked = 0;
    void need(unsigned n) {
        if (n > checked) {
            checked = n;
            plan.guards.push_back({RowGuard::Kind::require, n, false, {}, {}});
        }
    }

    bool step(const Instruction& op) {
        using enum Part;
        auto& dst = slots[op.result];
        const auto& a = slots[value(op, 0)];
        const auto& b = slots[value(op, 1)];
        const auto& t = op.target;
        if (t == "hp_field" && value(op, 0) == 1)
            return true;
        if (t == "hp_pack_bytes" && b.tag == word)
            dst = bytes;
        else if (t == "hp_text" && op.args[0].text.find('\0') == std::string::npos) {
            if (op.args[1].bits == 2) {
                dst = set;
                dst.bytes = op.args[0].text;
            } else if (!op.args[1].bits && op.args[0].text.size() <= 4096) {
                dst = text;
                dst.pieces.push_back({RowPiece::Kind::literal, 0, 0, op.args[0].text});
            } else
                return false;
        } else if (t == "hp_form" && op.args[0].text == "text")
            dst = form;
        else if (t == "hp_number" && op.args[2].text == "ℤ") {
            dst = number;
            const auto& s = op.args[1].text;
            auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), dst.lo);
            if (error != std::errc{} || end != s.data() + s.size() || dst.lo >= 65536)
                return false;
        } else if (t == "hp_length" && b.tag == bytes && b.lo == 0)
            dst = length;
        else if ((t == "hp_equal" || t == "hp_ne") &&
                 ((a.tag == number && b.tag == length) || (a.tag == length && b.tag == number))) {
            dst = condition;
            dst.test = {RowGuard::Kind::length, a.tag == number ? a.lo : b.lo, t == "hp_ne", {}, {}};
        } else if (t == "hp_member" && a.tag == point && b.tag == set) {
            dst = condition;
            dst.test = {RowGuard::Kind::member, a.lo, false, b.bytes, {}};
        } else if (t == "hp_not" && b.tag == condition) {
            dst = b;
            dst.test.invert = !dst.test.invert;
        } else if (t == "hp_guard" && a.tag == condition)
            dst = a;
        else if (t == "hp_range" && a.tag == number && b.tag == number && a.lo < b.lo)
            dst = {range, a.lo, b.lo};
        else if (t == "hp_drop" && a.tag == number && b.tag == bytes && b.lo + a.lo < 65536)
            dst = {bytes, b.lo + a.lo};
        else if (t == "hp_select" && a.tag == bytes && op.args[2].text.empty() &&
                 (b.tag == number || b.tag == range)) {
            const unsigned last = a.lo + (b.tag == number ? b.lo + 1 : b.hi);
            if (last > 65536)
                return false;
            need(last);
            dst = {b.tag == number ? point : slice, a.lo + b.lo, last};
        } else if (t == "hp_push" && !value(op, 0) && b.tag == point)
            dst = {list, b.lo, b.hi};
        else if (t == "hp_stack" && a.tag == list && !op.args[1].bits)
            dst = {slice, a.lo, a.hi};
        else if (t == "hp_decode" && a.tag == form && b.tag == slice) {
            dst = text;
            dst.pieces.push_back({RowPiece::Kind::slice, b.lo, b.hi - b.lo, {}});
        } else if (t == "hp_join_byte_text" && b.tag == bytes && slots[value(op, 4)].empty_text()) {
            need(b.lo + 1);
            dst = text;
            dst.pieces.push_back({RowPiece::Kind::map, b.lo, 0, op.args[5].text});
        } else if (t == "hp_join" && a.tag == text && b.tag == text &&
                   a.pieces.size() + b.pieces.size() <= 64) {
            dst = a;
            dst.pieces.insert(dst.pieces.end(), b.pieces.begin(), b.pieces.end());
        } else
            return false;
        return true;
    }

  public:
    std::optional<RowTransform> analyze(const Function& f) {
        if (f.parameters != Function::Parameters::unary || f.code.size() > 192 || f.values > 256)
            return {};
        slots.resize(f.values + 1);
        slots[3] = Part::word;
        const auto& c = f.code;
        for (size_t i = 0; i < c.size(); ++i) {
            const auto& op = c[i];
            auto& a = slots[value(op, 0)];
            if (op.action == Action::finish && a.tag == Part::text && i + 1 == c.size()) {
                plan.pieces = a.pieces;
                plan.output = plan.bounds();
                if (plan.valid())
                    return std::move(plan);
                return {};
            }
            if (op.action == Action::jump_unless && a.tag == Part::condition && i + 3 < c.size() &&
                c[i + 1].target == "hp_text" && !c[i + 1].args[1].bits &&
                c[i + 1].args[0].text.find('\0') == std::string::npos && c[i + 2].action == Action::finish &&
                value(c[i + 2], 0) == c[i + 1].result && c[i + 3].action == Action::label &&
                c[i + 3].target == op.target) {
                auto guard = a.test;
                guard.result = c[i + 1].args[0].text;
                plan.guards.push_back(std::move(guard));
                i += 3;
            } else if (op.action != Action::call || !step(op))
                return {};
        }
        return {};
    }
};

bool literal(const Instruction& op, Id wanted) {
    return op.result == wanted && op.target == "hp_text" && !op.args[1].bits && op.args[0].text.size() <= 1 &&
           op.args[0].text.find('\0') == std::string::npos;
}

// Accept a contiguous suffix. The checked fallback remains in ordinary
// SSA, so no calls, validation or effects can move past the new return.
void specialize_rows(Program& p, Function& f, const Bodies& bodies, const std::set<std::string>& cuts) {
    const auto& c = f.code;
    if (f.segment_maps.empty() || c.size() < 4 || c.back().action != Action::finish)
        return;
    auto pos = c.size() - 1;
    Id result = value(c.back(), 0);
    const bool pack = c[pos - 1].target == "hp_pack_bytes" && c[pos - 1].result == result;
    if (pack)
        result = value(c[--pos], 1);
    if (pos < 3)
        return;
    const auto& join = c[--pos];
    if (join.target != "hp_text_join" || join.result != result || !literal(c[pos - 1], value(join, 1)))
        return;
    const auto& sep = c[--pos].args[0].text;
    const auto& map = c[--pos];
    if (map.target != "hp_each" || map.result != value(join, 2) || !f.segment_maps.contains(map.result))
        return;
    auto plan = Project{}.analyze(*bodies.at(f.segment_maps.at(map.result)));
    if (!plan)
        return;
    auto& spec = plan->output;
    spec.bytes = pack;
    spec.separator = sep.empty() ? 0 : unsigned(uint8_t(sep.front())) + 1;
    Arg input = map.args[1];
    if (pos >= 2 && c[pos - 1].target == "hp_call" && c[pos - 1].result == input.id() &&
        f.direct_calls.contains(input.id()) && cuts.contains(f.direct_calls.at(input.id())) &&
        literal(c[pos - 2], value(c[pos - 1], 1)) && c[pos - 2].args[0].text.size() == 1) {
        spec.input = RowOutput::Input::text;
        spec.split = uint8_t(c[pos - 2].args[0].text.front());
        input = c[pos - 1].args[2];
        pos -= 2;
        if (pos >= 2 && c[pos - 1].target == "hp_decode" && c[pos - 1].result == input.id() &&
            c[pos - 2].target == "hp_form" && c[pos - 2].args[0].text == "text" &&
            c[pos - 2].result == value(c[pos - 1], 0)) {
            spec.input = RowOutput::Input::bytes;
            input = c[pos - 1].args[1];
            pos -= 2;
        }
    }
    if (!plan->valid())
        return;
    const auto symbol = f.symbol + "$rows";
    const auto kind =
        spec.input == RowOutput::Input::rows ? "projected text rows " : "split and projected text rows ";
    p.notes.push_back(f.title + "  " + kind + symbol);
    specialize(p, f, pos, {symbol, std::move(*plan)}, {}, input, join.args[3]);
}
} // namespace

void text_rows(ir::Program& program) {
    Bodies bodies;
    std::set<std::string> cuts;
    for (const auto& f : program.functions)
        bodies.emplace(f.symbol, &f);
    for (const auto& f : program.functions)
        if (splitting(f, bodies))
            cuts.insert(f.symbol);
    for (auto& f : program.functions)
        specialize_rows(program, f, bodies, cuts);
}
} // namespace hap::transform
