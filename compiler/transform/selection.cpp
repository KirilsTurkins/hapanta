#include "transform/optimize.hpp"
#include "common/result_tags.hpp"
#include "transform/selection.hpp"
#include "ir/handles.hpp"

#include <stdexcept>

namespace hap::transform {
namespace {
using namespace ir;
// Work backwards from the last consumer. A scalar comparison against a
// known vector cannot fail agreement. Keep threshold evaluation, user
// calls, and all shared masks at their original positions.
void masks(Function& fn, Program& program, const std::vector<unsigned>& uses) {
    std::vector<const Instruction*> defs(fn.values + 1);
    std::vector<bool> erased(fn.values + 1);
    for (const auto& op : fn.code)
        if (op.result)
            defs[op.result] = &op;
    auto single = [&](Id id) -> const Instruction* {
        return uses[id] == 1 && !erased[id] ? defs[id] : nullptr;
    };
    for (size_t i = fn.code.size(); i-- > 0;) {
        auto& op = fn.code[i];
        if (op.action != Action::call || erased[op.result] || op.args[1].kind != Arg::Kind::value)
            continue;
        const Instruction* select = nullptr;
        const Instruction* where = nullptr;
        std::string use;
        if (op.target == "hp_select") {
            select = &op;
            use = "filter";
        } else if (op.args[0].kind != Arg::Kind::null)
            continue;
        else if (op.target == "hp_where") {
            where = &op;
            use = "indices";
        } else if (op.target == "hp_length" || op.target == "hp_fold_add" || op.target == "hp_tree_add") {
            const auto prior = single(op.args[1].id());
            if (!i || !prior || prior != &fn.code[i - 1])
                continue;
            if (prior->target == "hp_select")
                select = prior;
            else if (prior->target == "hp_where" && op.target == "hp_length")
                where = prior;
            else
                continue;
            if (op.target != "hp_length" && !op.args[2].text.empty())
                continue;
            use = op.target == "hp_length" ? "count" : op.target == "hp_tree_add" ? "tree" : "sum";
        } else if (op.target == "hp_fold_and" || op.target == "hp_tree_and")
            use = "all";
        else if (op.target == "hp_fold_or" || op.target == "hp_tree_or")
            use = "any";
        else if (op.target == "hp_fold_xor" || op.target == "hp_tree_xor")
            use = "odd";
        else
            continue;
        if (select && !select->args[2].text.empty())
            continue;
        const auto input = select ? select : where ? where : &op;
        const auto condition = single(input->args[1].id());
        Combine combine = Combine::single;
        if (condition && condition->target == "hp_and")
            combine = Combine::both;
        if (condition && condition->target == "hp_or")
            combine = Combine::either;
        if (condition && condition->target == "hp_xor")
            combine = Combine::different;
        const bool pair = combine != Combine::single;
        const auto a = pair ? single(condition->args[0].id()) : condition;
        const auto b = pair ? single(condition->args[1].id()) : nullptr;
        const auto first = a ? comparison(fn, *a) : std::nullopt;
        const auto second = b ? comparison(fn, *b) : std::nullopt;
        if (!first || (pair && (!second || first->data != second->data))) {
            if (where && where != &op) {
                op.target = "hp_where_count";
                op.args = where->args;
                erased[where->result] = true;
                program.notes.push_back(fn.title + "  count flags without index storage");
            }
            continue;
        }
        const Id payload = select && first->data != select->args[0].id() ? select->args[0].id() : 0;
        if (payload) {
            // Keep the mask agreement check at the selector. The fifth
            // argument carries the other column, so two thresholds still
            // use the ordinary selector in this case.
            auto column = fn.dense.find(payload);
            if (pair || use == "tree" || column == fn.dense.end() || column->second.shape.size() != 1)
                continue;
        }
        // A checked pairwise reduction may fail on an earlier level
        // in a later block. Keep its original breadth-first schedule.
        if (use == "tree" && first->type == Element::i32)
            continue;
        if (!select && !where) {
            try {
                (void)axis_index(fn.dense.at(first->data).shape, op.args[2].text);
            } catch (const std::invalid_argument&) {
                continue;
            }
        }
        auto& k = program.kernels.emplace_back();
        k.type = first->type;
        if (use == "indices" || (payload && use != "count"))
            k.algorithm = Algorithm::matches;
        else
            k.algorithm =
                use == "filter" || use == "sum" || use == "tree" ? Algorithm::filter : Algorithm::count;
        k.symbol = "$filter_" + std::to_string(program.kernels.size());
        k.predicate = first->test;
        k.combine = combine;
        if (pair)
            k.second = second->test;
        const std::string type = k.type == Element::i32 ? "i32" : k.type == Element::f32 ? "f32" : "f64";
        if (payload)
            op.target = "hp_pick_" + use + "_" + type;
        else if (pair)
            op.target = "hp_bounds_" + use + "_" + type;
        else if (use == "indices")
            op.target = "hp_indices_" + type;
        else if (use == "sum" || use == "tree")
            op.target = "hp_selected_" + use + "_" + type;
        else if (use == "filter" || use == "count")
            op.target = "hp_dense_" + use + "_" + type;
        else
            op.target = "hp_mask_" + use + "_" + type;
        auto site = op.args[3];
        if (payload && select != &op) {
            site = select->args[3];
            if (use == "sum")
                site.text += '\0' + op.args[3].text;
        }
        op.args = {Arg::value(first->threshold), Arg::value(first->data), Arg::addr(k.symbol), site,
                   pair      ? Arg::value(second->threshold)
                   : payload ? Arg::value(payload)
                             : Arg{}};
        if (select && select != &op)
            erased[select->result] = true;
        if (where && where != &op)
            erased[where->result] = true;
        erased[condition->result] = true;
        if (pair)
            erased[a->result] = erased[b->result] = true;
        if (payload)
            program.notes.push_back(fn.title + "  select a different column without intermediate indices");
        if (use == "indices")
            program.notes.push_back(fn.title + "  match positions without a flag vector");
        if (select)
            program.notes.push_back(fn.title + "  comparison and selection → " + k.symbol);
        if (pair)
            program.notes.push_back(fn.title + "  two comparisons in one pass");
        if (use == "count")
            program.notes.push_back(fn.title + "  count without output storage");
        if (use == "sum")
            program.notes.push_back(fn.title + "  ordered sum with bounded filter storage");
        if (use == "tree")
            program.notes.push_back(fn.title + "  pairwise sum with bounded filter storage");
        if (!where && !select)
            program.notes.push_back(fn.title + "  " + use + " without a flag vector");
    }
    std::erase_if(fn.code, [&](const Instruction& op) { return erased[op.result]; });
}
// Limit an unshared grade or filter. Keep the final take for count
// validation. Only an exact literal may move across its producer.
std::string partial(std::vector<Instruction>& out, const Instruction& take,
                    const std::vector<unsigned>& uses) {
    if (out.empty() || take.target != "hp_take" || take.args[0].kind != Arg::Kind::value ||
        take.args[1].kind != Arg::Kind::value)
        return {};
    const auto& amount = take.args[0];
    const auto input = take.args[1].id();
    if (uses[input] != 1)
        return {};
    const bool literal = out.back().result == amount.id() && out.back().target == "hp_number" &&
                         out.back().args[2].text == "ℤ";
    if (out.size() <= size_t(literal))
        return {};
    auto& producer = out[out.size() - 1 - size_t(literal)];
    if (producer.result != input)
        return {};
    auto& name = producer.target;
    const bool filter = name.starts_with("hp_dense_filter_");
    const auto indices = name.starts_with("hp_indices_");
    if (filter || indices) {
        producer.args[4] = amount;
        if (indices)
            name.insert(3, "slice_");
        else
            name.replace(3, 5, "slice");
    } else {
        if (name == "hp_up" || name == "hp_down")
            producer.args[0] = amount;
        else if (name == "hp_order_up" || name == "hp_order_down")
            producer.args[4] = amount;
        else
            return {};
        name.insert(3, "partial_");
    }
    if (literal)
        std::swap(producer, out.back());
    if (indices)
        return "bounded match positions for take";
    return filter ? "bounded stable filter for take" : "bounded stable grade for take";
}
// The delimiter is often known even when the block comes from a dynamic
// record. Keep the two original sites for the non-vector fallback.
bool byte_query(Function& fn, Program& program, const std::vector<unsigned>& uses,
                const std::vector<int>& flags, Instruction& op, const Instruction& comparison) {
    const bool lookup = op.target == "hp_lookup";
    const bool typed = op.target == "hp_typed_where";
    const bool select = op.target == "hp_select";
    if (op.action != Action::call || ((!lookup && !typed && !select) && op.args[0].kind != Arg::Kind::null) ||
        !op.args[2].text.empty() || comparison.action != Action::call ||
        op.args[lookup ? 0 : 1].id() != comparison.result || uses.at(comparison.result) != 1 ||
        comparison.args[0].kind != Arg::Kind::value || comparison.args[1].kind != Arg::Kind::value)
        return false;
    ByteUse use;
    if (lookup) {
        const int wanted = flags.at(op.args[1].id());
        if (wanted < 0)
            return false;
        use = wanted ? ByteUse::first_true : ByteUse::first_false;
    } else if (op.target == "hp_where" || typed || select)
        use = ByteUse::positions;
    else if (op.target == "hp_where_count")
        use = ByteUse::count;
    else if (op.target == "hp_fold_and" || op.target == "hp_tree_and")
        use = ByteUse::all;
    else if (op.target == "hp_fold_or" || op.target == "hp_tree_or")
        use = ByteUse::any;
    else if (op.target == "hp_fold_xor" || op.target == "hp_tree_xor")
        use = ByteUse::odd;
    else
        return false;
    for (bool left : {false, true}) {
        auto check = predicate(comparison.target, left);
        if (!check)
            return false;
        const auto& threshold = comparison.args[left ? 0 : 1];
        const auto& input = comparison.args[left ? 1 : 0];
        auto t = fn.byte_ranks.find(threshold.id()), data = fn.byte_ranks.find(input.id());
        if (t == fn.byte_ranks.end() || t->second || (data != fn.byte_ranks.end() && data->second != 1))
            continue;
        auto& k = program.kernels.emplace_back();
        k.type = Element::u8;
        k.algorithm = Algorithm::matches;
        k.predicate = *check;
        k.symbol = "$byte_matches_" + std::to_string(program.kernels.size());
        const ByteQuery descriptor{*check, use, left, op.target.starts_with("hp_tree_")};
        if (typed || select) {
            auto sites = comparison.args[3].text + '\0' + op.args[3].text;
            op.target = typed ? "hp_byte_positions" : "hp_byte_select";
            op.args = {threshold, input, Arg::addr(k.symbol), Arg::str(sites), Arg::imm(descriptor.encode()),
                       op.args[0]};
            program.notes.push_back(fn.title +
                                    (typed ? "  typed byte positions without a flag vector "
                                           : "  byte mask selection without indices ") +
                                    k.symbol);
        } else {
            op.target = "hp_byte_query";
            op.args = {
                threshold, input, Arg::addr(k.symbol), comparison.args[3], Arg::imm(descriptor.encode()),
                op.args[3]};
            program.notes.push_back(fn.title + "  byte comparison without a flag vector " + k.symbol);
        }
        return true;
    }
    return false;
}
// A materialized comparison is still a dense one-pass operation.
// Existing reductions and searches get first choice of the predicate.
void byte_flags(Function& fn, Program& program) {
    for (auto& op : fn.code) {
        if (op.action != Action::call || op.args[0].kind != Arg::Kind::value ||
            op.args[1].kind != Arg::Kind::value)
            continue;
        for (bool left : {false, true}) {
            auto check = predicate(op.target, left);
            if (!check)
                break;
            auto threshold = op.args[left ? 0 : 1];
            auto input = op.args[left ? 1 : 0];
            auto t = fn.byte_ranks.find(threshold.id()), data = fn.byte_ranks.find(input.id());
            if (t == fn.byte_ranks.end() || t->second || (data != fn.byte_ranks.end() && !data->second))
                continue;
            auto& k = program.kernels.emplace_back();
            k.type = Element::u8;
            k.algorithm = Algorithm::flags;
            k.predicate = *check;
            k.symbol = "$byte_flags_" + std::to_string(program.kernels.size());
            const ByteQuery descriptor{*check, ByteUse::flags, left, false};
            op.target = "hp_byte_query";
            op.args = {threshold, input, Arg::addr(k.symbol), op.args[3], Arg::imm(descriptor.encode()),
                       op.args[3]};
            program.notes.push_back(fn.title + "  dense byte comparison " + k.symbol);
            break;
        }
    }
}

void rewrite(Function& fn, Program& program) {
    std::vector<unsigned> uses(fn.values + 1);
    for (auto& op : fn.code)
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++uses.at(arg.id());
    masks(fn, program, uses);
    std::vector<int> flags(fn.values + 1, -1);
    for (const auto& op : fn.code)
        if (op.target == "hp_flag" && op.args[0].kind == Arg::Kind::immediate)
            flags[op.result] = op.args[0].bits != 0;
    std::vector<Instruction> out;
    for (auto& op : fn.code) {
        if (op.target == "hp_select" && op.args[2].text.empty() && !out.empty()) {
            const auto& producer = out.back();
            if ((producer.target == "hp_up" || producer.target == "hp_down") &&
                producer.result == op.args[1].id() && uses[producer.result] == 1) {
                // Both diagnostic sites survive. A failed grade is still
                // reported before the first attempt to index the data.
                op.target = producer.target == "hp_up" ? "hp_order_up" : "hp_order_down";
                op.args[1] = producer.args[1];
                op.args[2] = producer.args[3];
                out.pop_back();
                program.notes.push_back(fn.title + "  stable grade and gather with native indices");
            }
        }
        // Only a single lookup for true can discard the suffix. Keep
        // both locations so validation faults belong to the search.
        if (op.target == "hp_lookup" && flags.at(op.args[1].id()) == 1 && !out.empty() &&
            out.back().target == "hp_search" && out.back().result == op.args[0].id() &&
            uses[out.back().result] == 1) {
            auto flag = op.args[1].id();
            const auto& prior = out.back();
            op.target = "hp_pattern_first";
            op.args = {prior.args[0], prior.args[1], prior.args[3], op.args[3]};
            out.pop_back();
            if (!out.empty() && out.back().target == "hp_flag" && out.back().result == flag &&
                uses[flag] == 1)
                out.pop_back();
            program.notes.push_back(fn.title + "  first pattern match without a flag vector");
        }
        if (!out.empty() && out.back().result == op.args[1].id() && uses[out.back().result] == 1) {
            const auto& prior = out.back();
            if ((op.target == "hp_where" || op.target == "hp_where_count") && prior.target == "hp_search") {
                op.target = op.target == "hp_where" ? "hp_pattern_indices" : "hp_pattern_count";
                op.args = {prior.args[0], prior.args[1], prior.args[3], op.args[3]};
                out.pop_back();
                program.notes.push_back(fn.title + "  overlapping matches without a flag vector");
            }
        }
        // Right-to-left evaluation can put the scalar form literal
        // between a mask and its consumer. Only cross that literal.
        if (op.target == "hp_typed_where" && out.size() >= 2 && out.back().target == "hp_form" &&
            out.back().result == op.args[0].id() &&
            byte_query(fn, program, uses, flags, op, out[out.size() - 2])) {
            out.erase(out.end() - 2);
        } else if (!out.empty() && byte_query(fn, program, uses, flags, op, out.back()))
            out.pop_back();
        if (auto note = partial(out, op, uses); !note.empty())
            program.notes.push_back(fn.title + "  " + note);
        out.push_back(std::move(op));
    }
    fn.code = std::move(out);
}
// Only a directly opened argument followed by a certified scalar
// consumer can observe a borrowed range. No values escape in a closure.
std::string segment_consumer(const ir::Function& body) {
    const auto& ops = body.code;
    if (ops.size() == 4 && ops[0].target == "hp_open" && ops[0].args[1].id() == 3 &&
        ops[1].target == "hp_form" && ops[1].args[0].text == "text" && ops[2].target == "hp_decode" &&
        ops[2].args[0].id() == ops[1].result && ops[2].args[1].id() == ops[0].result &&
        ops[3].action == ir::Action::finish && ops[3].args[0].id() == ops[2].result)
        return "scalars";
    if ((ops.size() != 3 && ops.size() != 4) || ops[0].target != "hp_open" || ops[0].args[1].id() != 3 ||
        ops[1].args[1].id() != ops[0].result || ops[1].args[0].kind != ir::Arg::Kind::null ||
        ops.back().action != ir::Action::finish || ops.back().args[0].id() != ops[ops.size() - 2].result)
        return {};
    const auto& t = ops[1].target;
    if (ops.size() == 3) {
        if (t == "hp_length")
            return "length";
        if ((t.starts_with("hp_fold_") || t.starts_with("hp_tree_")) && ir::reads_slice(t, 1))
            return "read";
    } else if (t == "hp_utf8" && ops[2].target == "hp_field" && ops[2].args[0].id() == ops[1].result &&
               ops[2].args[2].text == ResultTags(ops[1].args[2].text).success)
        return "text";
    return {};
}

// Mapping an exact, constant-seeded recurrence over the pieces of a
// cut has no observable intermediate boxes. A captured step has already
// been checked as the unique pure dyad by recurrence lowering.
struct SegmentFold {
    ir::Arg kernel, layout;
    std::string seed;
};
std::optional<SegmentFold> segment_fold(const ir::Function& body) {
    const auto& code = body.code;
    if (code.size() != 5 || code[3].target != "hp_step_reduce" || code[4].action != ir::Action::finish ||
        code[4].args[0].id() != code[3].result)
        return {};
    const auto& fold = code[3];
    const auto shape = RecurrenceShape::read(static_cast<unsigned>(fold.args[5].bits));
    if (shape.scan || shape.countdown || shape.mapping())
        return {};
    SegmentFold plan{fold.args[4], fold.args[5], {}};
    for (size_t i = 0; i < 3; ++i) {
        const auto& op = code[i];
        if (op.action != ir::Action::call)
            return {};
        if (op.result == fold.args[0].id()) {
            if (op.args[0].kind != ir::Arg::Kind::immediate ||
                (shape.state == Scalar::flag
                     ? op.target != "hp_flag"
                     : op.target != "hp_number" || op.args[2].text != scalar_name(shape.state)))
                return {};
            for (unsigned j = 0; j < 8; ++j)
                plan.seed.push_back(static_cast<char>(op.args[0].bits >> (j * 8)));
        } else if (op.result == fold.args[1].id()) {
            if (op.target != "hp_open" || op.args[1].id() != 3)
                return {};
        } else if (op.result == fold.args[2].id()) {
            if (op.target != "hp_field" || op.args[0].id() != 1)
                return {};
        } else
            return {};
    }
    return plan;
}

// A record seed must be a closed chain of distinct, typed literals.
// Follow the definitions instead of depending on their evaluation order.
// Count every instruction so no intervening fault or capture is elided.
std::optional<SegmentFold> segment_record(const ir::Function& body, const ir::Program& program) {
    const auto& code = body.code;
    if (code.size() < 7 || code.size() > 5 + 2 * max_state_fields)
        return {};
    const auto& fold = code[code.size() - 2];
    if (fold.target != "hp_record_reduce" || code.back().action != Action::finish ||
        code.back().args[0].id() != fold.result)
        return {};
    const auto it = std::find_if(program.recurrences.begin(), program.recurrences.end(),
                                 [&](const auto& k) { return k.symbol == fold.args[4].text; });
    if (it == program.recurrences.end() || !it->record() || it->shape.scan ||
        code.size() != 5 + 2 * it->fields.size())
        return {};
    std::map<Id, const Instruction*> defs;
    for (size_t i = 0; i + 2 < code.size(); ++i) {
        if (code[i].action != Action::call)
            return {};
        defs.emplace(code[i].result, &code[i]);
    }
    auto take = [&](const Arg& arg) -> const Instruction* {
        if (arg.kind != Arg::Kind::value)
            return nullptr;
        auto found = defs.extract(arg.id());
        return found.empty() ? nullptr : found.mapped();
    };
    auto open = take(fold.args[1]);
    auto step = take(fold.args[2]);
    auto record = take(fold.args[0]);
    if (!open || open->target != "hp_open" || open->args[1].id() != 3 || !step ||
        step->target != "hp_field" || step->args[0].id() != 1 || !record || record->target != "hp_record")
        return {};
    auto current = &record->args[0];
    std::map<std::string, const Instruction*, std::less<>> values;
    for (size_t i = 0; i < it->fields.size(); ++i) {
        auto link = take(*current);
        if (!link || link->target != "hp_with")
            return {};
        auto value = take(link->args[1]);
        if (!value || value->args[0].kind != Arg::Kind::immediate ||
            !values.emplace(link->args[2].text, value).second)
            return {};
        current = &link->args[0];
    }
    if (current->kind != Arg::Kind::null || !defs.empty())
        return {};
    SegmentFold plan{fold.args[4], fold.args[5], {}};
    for (const auto& field : it->fields) {
        auto value = values.find(field.name);
        if (value == values.end())
            return {};
        const auto& literal = *value->second;
        if (field.type == Scalar::flag
                ? literal.target != "hp_flag"
                : literal.target != "hp_number" || literal.args[2].text != scalar_name(field.type))
            return {};
        for (unsigned j = 0; j < 8; ++j)
            plan.seed.push_back(static_cast<char>(literal.args[0].bits >> (j * 8)));
    }
    return plan;
}

// The only observers of the length vector are its first value and a
// universal equality (or an existential difference) with that value.
// Retain at most one different width. The original, now tiny, comparison
// and fold preserve the result and all source locations, including forms.
void width_check(Function& fn, Program& program, const std::vector<unsigned>& users) {
    auto& code = fn.code;
    for (size_t i = 4; i < code.size(); ++i) {
        auto& lengths = code[i - 4];
        if (lengths.target != "hp_segment_length" || users[lengths.result] != 2)
            continue;
        auto& zero = code[i - 3];
        auto& first = code[i - 2];
        auto& test = code[i - 1];
        auto& fold = code[i];
        if (zero.target != "hp_number" || zero.args[2].text != "ℤ" || zero.args[1].text != "0" ||
            first.target != "hp_select" || !first.args[2].text.empty() ||
            first.args[0].id() != lengths.result || first.args[1].id() != zero.result ||
            users[test.result] != 1 || fold.args[0].kind != Arg::Kind::null ||
            fold.args[1].id() != test.result || !fold.args[2].text.empty())
            continue;
        if (!((test.args[0].id() == lengths.result && test.args[1].id() == first.result) ||
              (test.args[1].id() == lengths.result && test.args[0].id() == first.result)))
            continue;
        if ((test.target == "hp_ne" && (fold.target == "hp_fold_or" || fold.target == "hp_tree_or")) ||
            (test.target == "hp_equal" && (fold.target == "hp_fold_and" || fold.target == "hp_tree_and"))) {
            lengths.target = "hp_segment_widths";
            program.notes.push_back(fn.title + "  uniform width check with bounded storage");
        }
    }
}

// Two adjacent comparisons against the same marker vector provide cut
// and keep. Require single-use literals, masks and record, so there is
// no reordering across a fault or a request and no escaped shorter array.
bool filtered_cuts(Function& fn, Program& program, const std::vector<unsigned>& users) {
    std::vector<Instruction> out;
    bool changed = false;
    for (auto& op : fn.code) {
        const bool decode = op.target == "hp_segment_text" || op.target == "hp_segment_scalars";
        if (out.size() >= 7 &&
            (decode || op.target == "hp_segment_length" || op.target == "hp_segment_widths")) {
            auto* p = out.data() + out.size() - 7;
            auto comparison = [&](int i, std::string_view name, Id prior) {
                const auto& literal = p[i];
                const auto& test = p[i + 1];
                const auto& member = p[i + 2];
                return literal.target == "hp_number" && literal.args[2].text == "u8" &&
                       literal.args[0].bits <= 255 && users[literal.result] == 1 &&
                       test.target == "hp_byte_query" && test.args[0].id() == literal.result &&
                       ByteQuery::read(test.args[4].bits).use == ByteUse::flags && users[test.result] == 1 &&
                       member.target == "hp_with" && member.args[0].id() == prior &&
                       member.args[1].id() == test.result && member.args[2].text == name &&
                       users[member.result] == 1;
            };
            if (comparison(0, "cut", 0) && comparison(3, "keep", p[2].result) &&
                p[1].args[1].id() == p[4].args[1].id() && p[6].target == "hp_record" &&
                p[6].args[0].id() == p[5].result && users[p[6].result] == 1 &&
                op.args[0].id() == p[6].result) {
                std::string packed;
                auto predicate = [&](int i) {
                    const auto query = ByteQuery::read(p[i + 1].args[4].bits);
                    ByteThreshold level{static_cast<uint8_t>(p[i].args[0].bits), query.test,
                                        query.threshold_left};
                    packed += static_cast<char>(level.level);
                    packed += level.mode();
                    auto& k = program.kernels.emplace_back();
                    k.type = Element::u8;
                    k.algorithm = Algorithm::matches;
                    k.predicate = query.test;
                    k.symbol = "$cut_mask_" + std::to_string(program.kernels.size());
                    return Arg::addr(k.symbol);
                };
                auto cut = predicate(0);
                auto keep = predicate(3);
                packed += p[1].args[3].text + '\0' + p[4].args[3].text + '\0' + op.args[3].text + '\0' +
                          op.args[4].text;
                op.args = {p[1].args[1], op.args[1], op.args[2], Arg::str(std::move(packed)), cut, keep};
                // The filtered text path only specializes valid byte spans.
                // Other kinds and invalid spans replay the original callback,
                // preserving the distinction between ⊥ and a result projection.
                if (decode)
                    op.target = "hp_filtered_text";
                else
                    op.target.replace(3, 7, "filtered");
                out.resize(out.size() - 7);
                changed = true;
                program.notes.push_back(fn.title + "  filtered cut with two register masks");
            }
        }
        out.push_back(std::move(op));
    }
    fn.code = std::move(out);
    return changed;
}

// An immediately projected row needs only its requested column. The
// order of failures is still selection followed by projection. A vector
// search followed by .found likewise needs only the matching ordinals.
void projections(Function& fn, Program& program) {
    std::vector<unsigned> users(fn.values + 1);
    for (auto& op : fn.code)
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++users[arg.id()];
    std::vector<Instruction> out;
    out.reserve(fn.code.size());
    for (auto& op : fn.code) {
        if (op.target == "hp_field" && !out.empty() && out.back().result == op.args[0].id() &&
            users[out.back().result] == 1) {
            const auto& prior = out.back();
            if (prior.target == "hp_select" && prior.args[2].text.empty()) {
                op.target = "hp_select_field";
                op.args = {prior.args[0], prior.args[1], op.args[2],
                           Arg::str(prior.args[3].text + '\0' + op.args[3].text)};
                out.pop_back();
                program.notes.push_back(fn.title + "  select one field without constructing the row");
            } else if (prior.target == "hp_lookup" && op.args[2].text == "found") {
                op.target = "hp_positions";
                op.args = {prior.args[0], prior.args[1], prior.args[3], op.args[3]};
                out.pop_back();
                program.notes.push_back(fn.title + "  search directly into an index array");
            }
        }
        out.push_back(std::move(op));
    }
    fn.code = std::move(out);
}
} // namespace

bool opens_text(const ir::Function& body) {
    const auto kind = segment_consumer(body);
    return kind == "text" || kind == "scalars";
}

// Eliminate unused captures before proving a mapper. In particular a
// lexical alias of a standard operation may leave a dead field load.
void segments(ir::Program& program) {
    bool masks = false;
    std::map<std::string, std::string, std::less<>> consumers;
    std::map<std::string, SegmentFold, std::less<>> folds;
    std::map<std::string, std::string, std::less<>> projections;
    for (auto& f : program.functions) {
        auto use = segment_consumer(f);
        if (!use.empty())
            consumers.emplace(f.symbol, std::move(use));
        else if (auto fold = segment_fold(f))
            folds.emplace(f.symbol, std::move(*fold));
        else if (auto fields = segment_record(f, program))
            folds.emplace(f.symbol, std::move(*fields));
        const auto& code = f.code;
        if (code.size() == 3 && code[0].target == "hp_field" && code[0].args[0].id() == 3 &&
            code[1].target == "hp_box" && code[1].args[1].id() == code[0].result &&
            code[2].action == ir::Action::finish && code[2].args[0].id() == code[1].result)
            projections.emplace(f.symbol, code[0].args[2].text);
    }
    for (auto& fn : program.functions) {
        if (fn.segment_maps.empty())
            continue;
        std::vector<unsigned> users(fn.values + 1);
        std::vector<bool> packed(fn.values + 1);
        for (const auto& op : fn.code) {
            if (op.target == "hp_pack_bytes")
                packed[op.result] = true;
            for (const auto& arg : op.args)
                if (arg.kind == ir::Arg::Kind::value)
                    ++users[arg.id()];
        }
        std::vector<ir::Instruction> out;
        out.reserve(fn.code.size());
        for (auto& op : fn.code) {
            if (op.target == "hp_each" && fn.segment_maps.contains(op.result)) {
                if (auto use = projections.find(fn.segment_maps.at(op.result)); use != projections.end()) {
                    op.target = "hp_box_field";
                    op.args = {op.args[2], op.args[1], ir::Arg::str(use->second), op.args[3]};
                    program.notes.push_back(fn.title + "  boxed field projection");
                }
            }
            if (op.target == "hp_each" && !out.empty() && out.back().target == "hp_cut" &&
                out.back().result == op.args[1].id() && users[out.back().result] == 1 &&
                fn.segment_maps.contains(op.result)) {
                if (auto use = consumers.find(fn.segment_maps.at(op.result)); use != consumers.end()) {
                    auto& prior = out.back();
                    // A direct text decode can also take Unicode scalar
                    // words. An encoded input proves this cut sees bytes.
                    if (use->second == "scalars" && packed[prior.args[1].id()])
                        op.target = "hp_segment_text";
                    else
                        op.target = "hp_segment_" + use->second;
                    op.args = {prior.args[0], prior.args[1], op.args[2], prior.args[3], op.args[3]};
                    out.pop_back();
                    program.notes.push_back(fn.title + "  mapped cuts without intermediate boxes");
                } else if (auto it = folds.find(fn.segment_maps.at(op.result)); it != folds.end()) {
                    auto& prior = out.back();
                    const auto& fold = it->second;
                    auto sites = fold.seed + prior.args[3].text + '\0' + op.args[3].text;
                    op.target =
                        fold.layout.kind == Arg::Kind::string ? "hp_segment_record" : "hp_segment_fold";
                    op.args = {prior.args[0],       prior.args[1], op.args[2],
                               ir::Arg::str(sites), fold.kernel,   fold.layout};
                    out.pop_back();
                    program.notes.push_back(fn.title + "  ordered segment folds over contiguous runs " +
                                            fold.kernel.text);
                }
            }
            out.push_back(std::move(op));
        }
        fn.code = std::move(out);
        width_check(fn, program, users);
        masks |= filtered_cuts(fn, program, users);
    }
    if (masks)
        prune(program);
}

void selection(ir::Program& program) {
    for (auto& fn : program.functions)
        projections(fn, program);
    for (auto& fn : program.functions)
        rewrite(fn, program);
    bitmaps(program);
    for (auto& fn : program.functions)
        byte_flags(fn, program);
}
} // namespace hap::transform
