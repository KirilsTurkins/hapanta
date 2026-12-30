#include "transform/byte_domain.hpp"
#include "common/text_map.hpp"

#include <algorithm>
#include <map>
#include <set>

namespace hap::transform {
namespace {
using namespace ir;
using Bodies = std::map<std::string, const Function*>;

// Use the ordinary byte arithmetic and control-flow proof. A fragment
// can be a text literal or the checked decode of a singleton byte.
// An invalid decode is a replay marker, including when its value is
// subsequently discarded. No invalid fragment can reach an output.
struct Fragments {
    enum class Type { none, list, byte, form, text };
    struct Item {
        Type type{};
        std::string bytes;
    };
    std::vector<Item> values;
    bool invalid = false;
    explicit Fragments(size_t n) : values(n) {}
    void reset() {
        for (auto& v : values)
            v.type = Type::none;
        invalid = false;
    }
    bool other(const Instruction& op, int b) {
        auto slot = [&](const Arg& x) -> const Item& {
            return values.at(x.kind == Arg::Kind::value ? x.id() : 0);
        };
        auto& dst = values.at(op.result);
        const auto& left = slot(op.args[0]);
        const auto& right = slot(op.args[1]);
        const auto& t = op.target;
        if (t == "hp_text" && !op.args[1].bits && op.args[0].text.size() <= TextMap::width &&
            op.args[0].text.find('\0') == std::string::npos)
            dst = {Type::text, op.args[0].text};
        else if (t == "hp_push" && op.args[0].kind == Arg::Kind::null && b >= 0 && b < 256)
            dst = {Type::list, std::string(1, char(b))};
        else if (t == "hp_stack" && left.type == Type::list && !op.args[1].bits)
            dst = {Type::byte, left.bytes};
        else if (t == "hp_form" && op.args[0].text == "text")
            dst.type = Type::form;
        else if (t == "hp_decode" && left.type == Type::form && right.type == Type::byte) {
            invalid |= static_cast<unsigned char>(right.bytes[0]) >= 128;
            dst = {Type::text, right.bytes};
        } else if (t == "hp_join" && left.type == Type::text && right.type == Type::text &&
                   left.bytes.size() + right.bytes.size() <= TextMap::width)
            dst = {Type::text, left.bytes + right.bytes};
        else
            return false;
        return true;
    }
    bool append(ByteMap& map, Id id, int) {
        const auto& v = values.at(id);
        if (v.type != Type::text)
            return false;
        map.widths.push_back(invalid ? TextMap::replay : uint8_t(v.bytes.size()));
        map.table.append(v.bytes).append(TextMap::width - v.bytes.size(), '\0');
        return true;
    }
};

std::string translations(const Function& f) {
    if (f.parameters != Function::Parameters::unary || f.values > 512 ||
        std::ranges::none_of(
            f.code, [](const auto& op) { return op.target == "hp_text" || op.target == "hp_decode"; }))
        return {};
    Fragments proof(f.values + 1);
    auto table = domain::prove(f, proof);
    if (!table || std::ranges::all_of(table->widths, [](auto n) { return n == TextMap::replay; }))
        return {};
    return std::string(table->widths.begin(), table->widths.end()) + table->table;
}

bool true_unit(const Function& f) {
    const auto& c = f.code;
    return f.parameters == Function::Parameters::truth && c.size() == 2 &&
           (c.front().target == "hp_record" || c.front().target == "hp_unit") &&
           c.back().action == Action::finish && c.back().args[0].id() == c.front().result;
}

// Prove a delimiter reduction on the nonempty text-vector path. Walk
// all operations on that path, including any result validation. In
// particular, an unused call or a changed separator cannot be skipped.
bool delimiter_reduction(const Function& f, const Bodies& bodies) {
    if (f.parameters != Function::Parameters::binary || f.code.size() > 96 ||
        std::ranges::none_of(f.code, [](const auto& op) {
            return op.target == "hp_join_tree" || op.target == "hp_join_fold";
        }))
        return false;
    enum class Value {
        none,
        sep,
        words,
        shape,
        zero_shape,
        one,
        yes,
        no,
        text,
        texts,
        any,
        env,
        rule,
        params,
        capture,
        unit,
        answer
    };
    using enum Value;
    std::vector<Value> v(f.values + 1);
    std::vector<std::string> key(f.values + 1);
    v[2] = sep;
    v[3] = words;
    static constexpr char zero_extent[17]{1, 1};
    for (size_t i = 0; i < f.code.size(); ++i) {
        const auto& op = f.code[i];
        const auto& t = op.target;
        auto id = [&](size_t n) { return op.args[n].kind == Arg::Kind::value ? op.args[n].id() : 0; };
        const auto a = v[id(0)], b = v[id(1)];
        if (op.action == Action::finish)
            return a == answer;
        if (op.action == Action::jump_unless || op.action == Action::jump_if) {
            if (a != yes && a != no)
                return false;
            if ((op.action == Action::jump_if) == (a == yes)) {
                do {
                    if (++i == f.code.size())
                        return false;
                } while (f.code[i].action != Action::label || f.code[i].target != t);
            }
            continue;
        }
        if (op.action == Action::label)
            continue;
        if (op.action != Action::call)
            return false;
        auto& out = v[op.result];
        if (t == "hp_field" && id(0) == 1)
            out = capture;
        else if (t == "hp_form" && op.args[0].text == "text")
            out = text;
        else if (t == "hp_dimension" && a == text && !id(1) && op.args[2].text == ":")
            out = texts;
        else if (t == "hp_check" && ((a == sep && b == text) || (a == words && b == texts)))
            out = a;
        else if (t == "hp_shape" && b == words)
            out = shape;
        else if (t == "hp_array_literal" && op.args[2].text == "ℤ" &&
                 op.args[0].text == std::string_view(zero_extent, sizeof zero_extent))
            out = zero_shape;
        else if (t == "hp_same" && ((a == shape && b == zero_shape) || (a == zero_shape && b == shape)))
            out = no;
        else if (t == "hp_length" && b == shape)
            out = one;
        else if (t == "hp_number" && op.args[1].text == "1" && op.args[2].text == "ℤ")
            out = one;
        else if (t == "hp_equal" && a == one && b == one)
            out = yes;
        else if (t == "hp_guard" && (a == yes || a == no))
            out = a;
        else if (t == "hp_call" && !id(1) && v[id(2)] == yes && f.direct_calls.contains(op.result) &&
                 true_unit(*bodies.at(f.direct_calls.at(op.result))))
            out = unit;
        else if (t == "hp_ravel" && b == words)
            out = words;
        else if (t == "hp_any")
            out = any;
        else if (t == "hp_with" && !id(0) && b == sep) {
            out = env;
            key[op.result] = "field:" + op.args[2].text;
        } else if (t == "hp_rule_pp" && b == env && v[id(2)] == any && v[id(4)] == any) {
            out = rule;
            key[op.result] = key[id(1)];
        } else if (t == "hp_with" && !id(0) && b == rule && op.args[2].text == "verb") {
            out = params;
            key[op.result] = key[id(1)];
        } else if ((t == "hp_join_tree" || t == "hp_join_fold") && !id(0) && b == words &&
                   v[id(2)] == params && key[id(2)] == op.args[4].text)
            out = answer;
        else
            return false;
    }
    return false;
}

bool show_cell(const Function& f) {
    const auto& c = f.code;
    return f.parameters == Function::Parameters::unary && c.size() == 2 && c[0].target == "hp_show" &&
           !c[0].args[0].id() && c[0].args[1].id() == 3 && c[1].action == Action::finish &&
           c[1].args[0].id() == c[0].result;
}
} // namespace

void text_maps(ir::Program& program) {
    Bodies bodies;
    for (auto& f : program.functions)
        bodies.emplace(f.symbol, &f);
    std::set<std::string> joins, shows;
    std::map<std::string, std::string> tables;
    for (const auto& f : program.functions) {
        if (delimiter_reduction(f, bodies))
            joins.insert(f.symbol);
        if (show_cell(f))
            shows.insert(f.symbol);
    }
    for (const auto& f : program.functions)
        for (const auto& [id, symbol] : f.segment_maps)
            if (!tables.contains(symbol))
                tables.emplace(symbol, translations(*bodies.at(symbol)));
    for (auto& f : program.functions) {
        if (f.direct_calls.empty() && f.segment_maps.empty())
            continue;
        std::vector<unsigned> users(f.values + 1);
        for (const auto& op : f.code)
            for (const auto& a : op.args)
                if (a.kind == Arg::Kind::value)
                    ++users[a.id()];
        std::vector<Instruction> code;
        for (auto& op : f.code) {
            if (op.target == "hp_each" && f.segment_maps.contains(op.result)) {
                const auto& table = tables.at(f.segment_maps.at(op.result));
                if (!table.empty()) {
                    op.target = "hp_each_text";
                    op.args[4] = Arg::str(table);
                    program.notes.push_back(f.title + "  finite byte-to-text map");
                }
            }
            if (op.target == "hp_call" && f.direct_calls.contains(op.result) &&
                joins.contains(f.direct_calls.at(op.result))) {
                op.target = "hp_text_join";
                // Cross only a total, immutable string literal. Both
                // original call sites and both functions survive replay.
                auto pos = code.size();
                if (pos && code[pos - 1].target == "hp_text" && !code[pos - 1].args[1].bits)
                    --pos;
                if (pos && users[op.args[2].id()] == 1) {
                    const auto& map = code[pos - 1];
                    const bool pieces = map.target == "hp_each_text";
                    const bool shown = map.target == "hp_each" && f.segment_maps.contains(map.result) &&
                                       shows.contains(f.segment_maps.at(map.result));
                    if ((pieces || shown) && map.result == op.args[2].id()) {
                        op.target = pieces ? "hp_join_byte_text" : "hp_join_shown";
                        op.args = {map.args[2], map.args[1],
                                   op.args[0],  Arg::str(map.args[3].text + '\0' + op.args[3].text),
                                   op.args[1],  map.args[4]};
                        code.erase(code.begin() + static_cast<ptrdiff_t>(pos - 1));
                        program.notes.push_back(
                            f.title + (pieces ? "  fused byte-to-text join" : "  fused display join"));
                    }
                }
            }
            code.push_back(std::move(op));
        }
        f.code = std::move(code);
    }
}
} // namespace hap::transform
