#include "transform/records.hpp"
#include "transform/operation.hpp"
#include "common/record_columns.hpp"

#include <algorithm>
#include <set>

namespace hap::transform {
namespace {
using namespace ir;
struct Unsupported {};

// Work on the resolved body. Two field names that happen to spell the
// same way on different arguments refer to different memory.
class FormulaBuilder {
    const ColumnPattern left, right;
    Kernel map;
    ColumnFormula layout;
    std::map<Id, unsigned> values;
    unsigned slots[2]{};
    unsigned operations = 0;

    void constrain(std::string_view type) {
        if (type != "f32" && type != "f64" && type != "i32")
            throw Unsupported{};
        if (!layout.type.empty() && layout.type != type)
            throw Unsupported{};
        layout.type = type;
        map.type = type == "f32" ? Element::f32 : type == "f64" ? Element::f64 : Element::i32;
    }
    unsigned append(Term term, const std::string& site = {}) {
        auto slot = static_cast<unsigned>(map.nodes.size());
        map.nodes.push_back(term);
        map.sites.push_back(site);
        return slot;
    }
    unsigned source(Id id, const std::string& name) {
        if (id != 2 && id != 3)
            throw Unsupported{};
        const auto pattern = id == 2 ? left : right;
        if (name.empty())
            constrain(pattern.scalar);
        else {
            if (!pattern.fields)
                throw Unsupported{};
            auto field = pattern.fields->find(name);
            if (field == pattern.fields->end())
                throw Unsupported{};
            constrain(field->second);
        }
        ColumnRead item{id, name};
        const auto n = layout.inputs.size();
        for (size_t i = 0; i < n; ++i)
            if (layout.inputs[i] == item)
                return slots[i];
        if (n >= 2)
            throw Unsupported{};
        layout.inputs.push_back(std::move(item));
        slots[n] = append({n ? Op::left : Op::right});
        return slots[n];
    }
    unsigned value(const Arg& arg) {
        if (arg.kind != Arg::Kind::value)
            throw Unsupported{};
        if (auto pos = values.find(arg.id()); pos != values.end())
            return pos->second;
        return source(arg.id(), {});
    }
    unsigned translate(const Instruction& op) {
        const auto& args = op.args;
        if (op.target == "hp_field") {
            if (args[2].kind != Arg::Kind::string || args[2].text.empty())
                throw Unsupported{};
            return source(args[0].id(), args[2].text);
        }
        if (op.target == "hp_number") {
            constrain(args[2].text);
            return append({Op::literal, 0, 0, args[0].bits});
        }
        auto primitive = arithmetic_operation(op.target);
        if (!primitive || args[2].kind != Arg::Kind::null)
            throw Unsupported{};
        const bool pair = arity(*primitive) == 2;
        if (args[0].kind != (pair ? Arg::Kind::value : Arg::Kind::null))
            throw Unsupported{};
        const auto y = value(args[1]);
        const auto x = pair ? value(args[0]) : y;
        if (!allowed_arithmetic(map.type, *primitive))
            throw Unsupported{};
        ++operations;
        return append({*primitive, x, pair ? y : 0}, args[3].text);
    }

  public:
    FormulaBuilder(ColumnPattern a, ColumnPattern b) : left(a), right(b) {}
    Formula build(const Function& fn) {
        if (fn.code.size() < 3 || fn.code.size() > 128 || fn.code.back().action != Action::finish)
            throw Unsupported{};
        const auto& answer = fn.code.back().args[0];
        // Never lose an unused expression that could raise a fault.
        std::set<Id> live{answer.id()};
        for (auto i = fn.code.size() - 1; i-- > 0;) {
            const auto& op = fn.code[i];
            if (op.action != Action::call || !live.contains(op.result))
                throw Unsupported{};
            for (auto& arg : op.args)
                if (arg.kind == Arg::Kind::value)
                    live.insert(arg.id());
        }
        for (size_t i = 0; i + 1 < fn.code.size(); ++i)
            values.emplace(fn.code[i].result, translate(fn.code[i]));
        if (!operations)
            throw Unsupported{};
        map.result = value(answer);
        map.monad = layout.inputs.size() == 1;
        auto encoded = layout.encode();
        if (!ColumnFormula::read(encoded))
            throw Unsupported{};
        return {std::move(map), std::move(encoded)};
    }
};
} // namespace
std::optional<Formula> column_formula(const ir::Function& fn, ColumnPattern left, ColumnPattern right) {
    try {
        return FormulaBuilder(left, right).build(fn);
    } catch (const Unsupported&) {
        return {};
    }
}
} // namespace hap::transform
