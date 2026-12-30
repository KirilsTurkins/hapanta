#include "transform/recurrence.hpp"
#include "transform/packing.hpp"

#include <map>

namespace hap::transform {
namespace {
using namespace ir;
using S = StepOp;
struct Unsupported {};

const std::map<std::string_view, S> operations{
    {"hp_add", S::add},     {"hp_sub", S::sub},     {"hp_mul", S::mul},     {"hp_min", S::minimum},
    {"hp_max", S::maximum}, {"hp_neg", S::negate},  {"hp_band", S::band},   {"hp_bor", S::bor},
    {"hp_bxor", S::bxor},   {"hp_bnot", S::invert}, {"hp_and", S::band},    {"hp_or", S::bor},
    {"hp_xor", S::bxor},    {"hp_not", S::invert},  {"hp_lt", S::lt},       {"hp_le", S::le},
    {"hp_gt", S::gt},       {"hp_ge", S::ge},       {"hp_equal", S::equal}, {"hp_ne", S::ne},
    {"hp_same", S::equal},  {"hp_different", S::ne}};

struct Lower {
    Recurrence loop;
    std::map<Id, unsigned> definitions{{2, 0}, {3, 1}};
    std::string label;
    unsigned guard = 0;
    bool mapping = false;
    unsigned read(const Arg& a) const {
        auto it = definitions.find(a.id());
        if (a.kind != Arg::Kind::value || it == definitions.end())
            throw Unsupported{};
        return it->second;
    }
    unsigned put(Step op) {
        const auto id = static_cast<unsigned>(loop.code.size());
        loop.code.push_back(op);
        return id;
    }
    unsigned value(const Instruction& op) {
        const auto& t = op.target;
        if (t == "hp_number" || t == "hp_flag") {
            const auto type = t == "hp_flag" ? Scalar::flag
                              : mapping      ? word_type(op.args[2].text)
                                             : scalar_type(op.args[2].text);
            if (!word_width(type))
                throw Unsupported{};
            return put({S::literal, type, 0, 0, op.args[0].bits});
        }
        if (mapping && t == "hp_text" && !op.args[1].bits && op.args[0].text.size() <= 255) {
            loop.labels.push_back(op.args[0].text);
            return put({S::literal, Scalar::label, 0, 0, loop.labels.size() - 1});
        }
        if (t == "hp_guard") {
            auto cond = read(op.args[0]);
            if (loop.code[cond].type != Scalar::flag)
                throw Unsupported{};
            return cond;
        }
        auto it = operations.find(t);
        if (it == operations.end())
            throw Unsupported{};
        const auto kind = it->second;
        auto a = read(op.args[step_binary(kind) ? 0 : 1]);
        auto b = step_binary(kind) ? read(op.args[1]) : 0u;
        auto type = loop.code[a].type;
        if (kind == S::invert || (kind >= S::band && kind <= S::bxor)) {
            const bool logical = t == "hp_and" || t == "hp_or" || t == "hp_xor" || t == "hp_not";
            if ((type == Scalar::flag) != logical)
                throw Unsupported{};
        }
        return put({kind, step_condition(kind) ? Scalar::flag : type, a, b});
    }
    using Row = std::map<std::string, unsigned, std::less<>>;
    std::map<Id, Row> members, rows;

    bool record_call(const Instruction& op) {
        if (op.target == "hp_field") {
            auto row = rows.find(op.args[0].id());
            if (row == rows.end())
                return false;
            auto cell = row->second.find(op.args[2].text);
            if (cell == row->second.end())
                throw Unsupported{};
            definitions.emplace(op.result, cell->second);
            return true;
        }
        if (op.target == "hp_with") {
            Row next;
            if (op.args[0].kind != Arg::Kind::null) {
                auto source = members.find(op.args[0].id());
                if (source == members.end())
                    throw Unsupported{};
                next = source->second;
            }
            if (!next.emplace(op.args[2].text, read(op.args[1])).second)
                throw Unsupported{};
            members.emplace(op.result, std::move(next));
            return true;
        }
        if (op.target != "hp_record")
            return false;
        auto source = members.find(op.args[0].id());
        if (source == members.end())
            throw Unsupported{};
        rows.emplace(op.result, source->second);
        return true;
    }
    void publish(const Arg& result) {
        auto row = rows.find(result.id());
        if (row == rows.end() || row->second.size() != loop.fields.size())
            throw Unsupported{};
        for (unsigned j = 0; j < loop.fields.size(); ++j) {
            auto cell = row->second.find(loop.fields[j].name);
            if (cell == row->second.end())
                throw Unsupported{};
            put({S::assign, Scalar::none, cell->second, j});
        }
        put({S::yield, Scalar::none});
    }
    // Compose scalar helper equations inside a typed map or ordered
    // loop. A helper's early result is local to that helper. Convert
    // disjoint arms into masks only when the extra work is total.
    unsigned compose(const Instruction& op, const Recurrence& helper) {
        const auto shape = helper.shape;
        if (!shape.mapping() || !helper.labels.empty() ||
            ((shape.state != Scalar::none) != (op.args[1].kind == Arg::Kind::value)))
            throw Unsupported{};
        std::vector<unsigned> nodes(helper.code.size());
        for (unsigned j = 0; j < 2; ++j) {
            if (!j && shape.state == Scalar::none)
                continue;
            nodes[j] = read(op.args[1 + j]);
            if (loop.code[nodes[j]].type != helper.code[j].type)
                throw Unsupported{};
        }
        std::optional<unsigned> previous;
        unsigned condition = 0;
        bool guarded = false;
        std::optional<unsigned> result;
        for (unsigned i = 2; i < helper.code.size(); ++i) {
            auto step = helper.code[i];
            if (guarded &&
                (step.op == S::add || step.op == S::sub || step.op == S::mul || step.op == S::negate))
                throw Unsupported{};
            if (step.op == S::skip) {
                condition = nodes[step.a];
                guarded = true;
                continue;
            }
            if (step.op == S::yield) {
                auto term = nodes[step.a];
                if (!guarded)
                    return term;
                if (!integer_scalar(shape.output) && shape.output != Scalar::flag)
                    throw Unsupported{};
                const bool last = i + 1 == helper.code.size();
                if (loop.code[term].op == S::literal && !loop.code[term].bits) {
                    if (last)
                        return result.value_or(term);
                } else {
                    auto mask = condition;
                    if (previous) {
                        auto available = put({S::invert, Scalar::flag, *previous});
                        mask = last ? available : put({S::band, Scalar::flag, available, condition});
                    }
                    if (shape.output != Scalar::flag)
                        mask = put({S::mask, shape.output, mask});
                    auto selected = put({S::band, shape.output, mask, term});
                    result = result ? put({S::bor, shape.output, selected, *result}) : selected;
                    if (last)
                        return *result;
                }
                previous = previous ? put({S::bor, Scalar::flag, *previous, condition}) : condition;
                continue;
            }
            if (step.op != S::literal) {
                if (!step_value(step.op))
                    throw Unsupported{};
                step.a = nodes[step.a];
                if (step_binary(step.op))
                    step.b = nodes[step.b];
            }
            nodes[i] = put(step);
        }
        throw Unsupported{};
    }
    void body(std::span<const Instruction> code, const Function* origin = nullptr) {
        put({S::state, loop.shape.state});
        put({S::input, loop.shape.input});
        if (loop.record()) {
            definitions.erase(2);
            for (unsigned i = 0; i < loop.fields.size(); ++i) {
                const auto& field = loop.fields[i];
                rows[2][field.name] = i ? put({S::state, field.type}) : 0u;
            }
        }
        for (size_t i = 0; i < code.size(); ++i) {
            const auto& op = code[i];
            if (op.action == Action::finish) {
                if (loop.record()) {
                    publish(op.args[0]);
                    continue;
                }
                const auto source = read(op.args[0]);
                if (mapping && !loop.shape.mapping())
                    loop.shape.output = loop.code[source].type;
                put({S::yield, Scalar::none, source});
            } else if (op.action == Action::jump_unless) {
                if (guard)
                    throw Unsupported{};
                guard = put({S::skip, Scalar::none, read(op.args[0])});
                label = op.target;
            } else if (op.action == Action::label) {
                if (!guard || op.target != label)
                    throw Unsupported{};
                loop.code[guard].b = static_cast<unsigned>(loop.code.size());
                guard = 0;
            } else if (op.action == Action::call) {
                if (origin && op.target == "hp_call") {
                    auto helper = origin->word_helpers.find(op.result);
                    if (helper == origin->word_helpers.end())
                        throw Unsupported{};
                    definitions.emplace(op.result, compose(op, *helper->second));
                    continue;
                }
                if (loop.record() && record_call(op))
                    continue;
                // A fixed-form decode immediately after a pack observes
                // the bits in the original word, even for signed zeros.
                if (mapping && op.target == "hp_pack_bytes" && i + 2 < code.size()) {
                    auto& type = code[i + 1];
                    auto& decode = code[i + 2];
                    if (type.target != "hp_form" || decode.target != "hp_decode" ||
                        decode.args[0].id() != type.result || decode.args[1].id() != op.result)
                        throw Unsupported{};
                    definitions.emplace(decode.result,
                                        put({S::retype, word_type(type.args[0].text), read(op.args[1])}));
                    i += 2;
                } else if (auto count = packed_value(code, i)) {
                    // The recurrence verifier checks that the promotion
                    // is exact for every possible input of this type.
                    definitions.emplace(code[i + count].result, put({S::promote, scalar_type(op.args[0].text),
                                                                     read(code[i + 1].args[1])}));
                    i += count;
                } else
                    definitions.emplace(op.result, value(op));
            } else
                throw Unsupported{};
        }
    }
};
} // namespace

Scalar scalar_parameter(const E& parameter, bool vector) {
    if (!parameter || parameter->kind != Syntax::call || parameter->args[0]->text != "∷" ||
        !parameter->args[1] || parameter->args[1]->kind != Syntax::name)
        return Scalar::none;
    auto type = parameter->args[2];
    if (vector) {
        if (type->kind != Syntax::bracket || type->labels.size() != 1 || !type->labels.front().empty() ||
            !type->args[1] || type->args[1]->kind != Syntax::wildcard)
            return Scalar::none;
        type = type->args[0];
    }
    return type->kind == Syntax::name ? scalar_type(type->text) : Scalar::none;
}

std::optional<ir::Recurrence> word_map(const Stmt& s, const ir::Function& fn) {
    if (s.effect || s.kind != Statement::equation || fn.code.size() > 256)
        return {};
    auto parameter = [](const E& p) {
        if (!p || p->kind != Syntax::call || p->args[0]->text != "∷" || !p->args[1] ||
            p->args[1]->kind != Syntax::name || p->args[2]->kind != Syntax::name)
            return Scalar::none;
        return word_type(p->args[2]->text);
    };
    Lower lower;
    lower.mapping = true;
    auto& k = lower.loop;
    k.shape = {parameter(s.left), parameter(s.right)};
    if (!word_width(k.shape.input) || (s.left && !word_width(k.shape.state)))
        return {};
    try {
        lower.body(PackedBody(fn, true).code, &fn);
        if (k.shape.mapping() && k.valid())
            return std::move(k);
    } catch (const Unsupported&) {
    }
    return {};
}

std::optional<ir::Recurrence> recurrence(const Stmt& s, const ir::Function& fn, bool scan,
                                         const std::vector<ir::StateField>* fields) {
    if (s.effect || s.kind != Statement::equation)
        return {};
    Lower lower;
    auto& k = lower.loop;
    k.shape = {scalar_parameter(s.left), scalar_parameter(s.right), scan};
    if (fields && !fields->empty()) {
        k.fields = *fields;
        k.shape.state = fields->front().type;
    }
    if (fn.code.size() > (k.record() || k.byte_transition() ? 640u : 256u))
        return {};
    if (!scalar_width(k.shape.state) || !scalar_width(k.shape.input))
        return {};
    try {
        lower.body(PackedBody(fn, true).code, &fn);
        if (k.valid())
            return std::move(k);
    } catch (const Unsupported&) {
    }
    return {};
}

// Extract the transition after a proved zero guard. Every remaining
// return must call this equation with the counter reduced by exactly
// one. Arithmetic producing the next state remains in source order.
std::optional<ir::Recurrence> countdown(const Stmt& s, const ir::Function& fn) {
    if (s.effect || s.kind != Statement::equation || fn.code.size() < 10 || fn.code.size() > 256)
        return {};
    Lower lower;
    auto& k = lower.loop;
    k.shape = {scalar_parameter(s.left), scalar_parameter(s.right), false, true};
    if (!scalar_width(k.shape.state) || !integer_scalar(k.shape.input))
        return {};
    const PackedBody filtered(fn);
    const auto ops = filtered.code;
    if (ops.size() < 10)
        return {};
    auto number = [&](const Instruction& op, uint64_t bits) {
        return op.target == "hp_number" && op.args[0].bits == bits &&
               op.args[2].text == scalar_name(k.shape.input);
    };
    const auto& test = ops[2];
    const bool direct = test.args[0].id() == 3 && test.args[1].id() == ops[1].result;
    const bool reverse = test.args[1].id() == 3 && test.args[0].id() == ops[1].result;
    if (ops[0].target != "hp_self" || !number(ops[1], 0) || (!direct && !reverse) ||
        (test.target != "hp_equal" && test.target != "hp_same" &&
         test.target != (direct ? "hp_le" : "hp_ge")) ||
        ops[3].target != "hp_guard" || ops[3].args[0].id() != test.result ||
        ops[4].action != Action::jump_unless || ops[4].args[0].id() != ops[3].result ||
        ops[5].action != Action::finish || ops[5].args[0].id() != 2 || ops[6].action != Action::label ||
        ops[6].target != ops[4].target)
        return {};

    std::vector<const Instruction*> defs(fn.values + 1);
    std::vector<unsigned> users(fn.values + 1);
    std::vector<bool> skip(fn.values + 1);
    for (auto& op : ops) {
        if (op.result)
            defs[op.result] = &op;
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++users[arg.id()];
    }
    for (size_t i = 7; i < ops.size(); ++i) {
        const auto& op = ops[i];
        if (op.action != Action::finish)
            continue;
        const auto& recur = ops[i - 1];
        if (recur.target != "hp_recur" || recur.args[0].id() != ops[0].result ||
            recur.result != op.args[0].id() || users[recur.result] != 1)
            return {};
        const auto* sub = defs[recur.args[2].id()];
        if (!sub || sub->target != "hp_sub" || sub->args[0].id() != 3)
            return {};
        const auto* one = defs[sub->args[1].id()];
        if (!one || !number(*one, 1))
            return {};
        // The loop invariant proves n > 0 here. Keep a shared decrement
        // if the step also uses n-1 in the expression for the new state.
        if (users[sub->result] == 1)
            skip[sub->result] = true;
        skip[recur.result] = true;
    }
    Function step;
    for (size_t i = 7; i < ops.size(); ++i) {
        if (skip[ops[i].result])
            continue;
        auto& next = step.code.emplace_back(ops[i]);
        if (next.action == Action::finish)
            next.args[0] = ops[i - 1].args[1];
    }
    try {
        lower.body(step.code);
        if (k.valid())
            return std::move(k);
    } catch (const Unsupported&) {
    }
    return {};
}
} // namespace hap::transform
