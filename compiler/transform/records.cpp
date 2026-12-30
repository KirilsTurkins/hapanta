#include "transform/records.hpp"

#include "common/record_columns.hpp"

#include <algorithm>
#include <set>

namespace hap::transform {
namespace {
using Kind = ir::RecordOp::Kind;
bool call(const E& x, std::string_view glyph) {
    return x && x->kind == Syntax::call && x->args[0]->kind == Syntax::primitive &&
           x->args[0]->text == glyph && x->args[1];
}
bool named_arg(const E& x, const E& name) {
    return x && x->kind == Syntax::name && x->text == name->text;
}
bool integer(const E& x) {
    return call(x, "∷") && x->args[2]->kind == Syntax::name && x->args[2]->text == "ℤ";
}
} // namespace
std::optional<ir::RecordOp> record_operation(const Stmt& fn, const std::optional<ir::PairFields>& right,
                                             const std::optional<Shape>& cell, const Resolutions& resolutions,
                                             const Records& records) {
    using ir::RecordOp;
    const auto& expr = fn.value;
    if (fn.effect || !expr || !call(fn.right, "∷"))
        return {};
    const auto& y = fn.right->args[1];
    if (fn.left) {
        if (!integer(fn.left) || !integer(fn.right) || expr->kind != Syntax::record || expr->args.size() != 2)
            return {};
        const auto& x = fn.left->args[1];
        const auto& a = expr->args[0];
        const auto& b = expr->args[1];
        if ((named_arg(a, x) && named_arg(b, y)) || (named_arg(b, x) && named_arg(a, y)))
            return RecordOp{Kind::pair, ir::pair_fields(expr->labels[0], expr->labels[1]), {}};
        return {};
    }
    if (!right || !cell)
        return {};
    if (cell->empty() && call(expr, "×")) {
        const auto& a = expr->args[1];
        const auto& b = expr->args[2];
        if (a->kind != Syntax::field || b->kind != Syntax::field || !named_arg(a->args[0], y) ||
            !named_arg(b->args[0], y) || ir::pair_fields(a->text, b->text) != *right)
            return {};
        return RecordOp{Kind::product, *right, {}};
    }
    if (cell->size() != 1 || cell->front().length != unknown || !named(*cell) || expr->kind != Syntax::call ||
        expr->args[1])
        return {};
    const auto& fold = expr->args[0];
    const auto axis = cell->front().name;
    if (fold->kind != Syntax::modifier || fold->text != "/" || fold->args[0]->kind != Syntax::primitive ||
        fold->args[0]->text != "+" || (!fold->labels.empty() && fold->labels[0] != axis))
        return {};
    const auto& map = expr->args[2];
    if (map->kind != Syntax::call || map->args[1] || !named_arg(map->args[2], y))
        return {};
    auto method = resolutions.find(map->args[0].get());
    if (method == resolutions.end())
        return {};
    auto product = records.find(method->second);
    if (product == records.end() || product->second.kind != Kind::product || product->second.fields != *right)
        return {};
    return RecordOp{Kind::total, *right, axis};
}

// Inspect resolved operations rather than the spelling of a constructor.
// Every field read must contribute to the result. An unused read might
// still be a missing-field fault, so it blocks this transformation.
std::optional<std::string> record_columns(const Stmt& fn, const ir::Function& body) {
    using A = ir::Action;
    using K = ir::Arg::Kind;
    if (fn.effect || !call(fn.right, "∷") || (fn.left && !call(fn.left, "∷")) || body.code.size() < 2 ||
        body.code.back().action != A::finish)
        return {};
    std::map<unsigned, ColumnSource> values;
    if (fn.left)
        values.emplace(2, ColumnSource{2, {}, {}});
    values.emplace(3, ColumnSource{3, {}, {}});
    std::set<unsigned> pending;
    unsigned previous = 0, result = 0;
    ColumnPlan layout;
    for (size_t i = 0; i + 1 < body.code.size(); ++i) {
        const auto& op = body.code[i];
        if (op.action != A::call || result)
            return {};
        const auto source = op.args[0].id();
        if (op.target == "hp_field") {
            if ((source != 2 && source != 3) || !values.contains(source) || op.args[2].kind != K::string ||
                op.args[2].text.empty())
                return {};
            values.emplace(op.result, ColumnSource{source, op.args[2].text, {}});
            pending.insert(op.result);
        } else if (op.target == "hp_with") {
            const auto v = op.args[1].id();
            if (source != previous || !values.contains(v) || op.args[2].kind != K::string ||
                op.args[2].text.empty())
                return {};
            auto field = values.at(v);
            field.result = op.args[2].text;
            layout.push_back(std::move(field));
            pending.erase(v);
            previous = op.result;
        } else if (op.target == "hp_record" && previous && source == previous) {
            result = op.result;
        } else
            return {};
    }
    const auto answer = body.code.back().args[0].id();
    if (layout.empty()) {
        if (!values.contains(answer) || values.at(answer).member.empty())
            return {};
        layout.push_back(values.at(answer));
        pending.erase(answer);
    } else if (!result || answer != result)
        return {};
    if (!pending.empty())
        return {};
    auto bytes = encode_columns(layout);
    if (!decode_columns(bytes))
        return {};
    return bytes;
}

void fold_records(ir::Program& program) {
    for (auto& f : program.functions) {
        if (f.records.empty())
            continue;
        std::vector<unsigned> uses(f.values + 1);
        for (auto& op : f.code)
            for (auto& a : op.args)
                if (a.kind == ir::Arg::Kind::value)
                    ++uses.at(a.id());
        std::vector<ir::Instruction> out;
        for (auto& op : f.code) {
            if (op.target == "hp_call" && !out.empty() && out.back().target == "hp_call") {
                const auto& previous = out.back();
                auto producer = f.records.find(previous.result);
                auto consumer = f.records.find(op.result);
                // Both calls must be adjacent. Do not elide a record
                // observed by a second expression or move a possible
                // shape fault across an intervening operation.
                if (producer != f.records.end() && consumer != f.records.end() &&
                    producer->second.kind == Kind::pair && consumer->second.kind == Kind::total &&
                    op.args[2].id() == previous.result && uses[previous.result] == 1 &&
                    producer->second.fields == consumer->second.fields) {
                    const auto& axis = consumer->second.axis;
                    op.target = "hp_sum_products";
                    op.args[0] = previous.args[1];
                    op.args[1] = previous.args[2];
                    op.args[2] = ir::Arg::str(axis);
                    out.pop_back();
                    program.notes.push_back(f.title + "  exact sum of products on " + axis +
                                            " without record arrays");
                }
            }
            out.push_back(std::move(op));
        }
        f.code = std::move(out);
    }
}
} // namespace hap::transform
