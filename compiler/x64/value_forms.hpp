#pragma once

#include "x64/value_plan.hpp"
#include "common/form_info.hpp"

#include <algorithm>

namespace hap::x64::value_code {
// Facts describe only the success path of an immutable producer. A
// zero visit count means unknown. A form does not imply a known rank
// or a particular element (for example the result of describing a row).
struct FormFact {
    unsigned visits = 0, depth = 0;
    Word rank = 0, element = 0;
    bool record = false;

    static FormFact primitive(Word form) {
        return {1, 0, rt::transient::number_word(0), form};
    }
    static FormFact fields() {
        return {1, 0, rt::transient::number_word(0), 0, true};
    }
    bool include(const FormFact& member) {
        // Count each incoming edge, including repeated uses of the same
        // subrecord. Do not expand a DAG or overflow a visit counter.
        if (!member.visits || member.depth >= form_depth_limit || member.visits > form_visit_limit - visits)
            return false;
        visits += member.visits;
        depth = std::max(depth, member.depth + 1);
        return true;
    }
};

// Read facts through the same SSA ids that carry the original arguments.
// No fact about a conditional exit is propagated across an inline join.
class FormFacts {
    using Mode = Step::Mode;
    using K = ir::Arg::Kind;
    std::vector<FormFact> facts;

    FormFact read(const ir::Arg& arg) const {
        return arg.kind == K::value ? facts.at(arg.id()) : FormFact{};
    }
    Word inspect(const Step& step) const {
        using namespace rt::transient;
        if (step.args[2].kind != K::immediate)
            return 0;
        if (step.helper == "hp_local_form_part") {
            const auto arg = read(step.args[1]);
            switch (static_cast<FormPart>(step.args[2].bits)) {
            case FormPart::form:
                return arg.visits ? yes : 0;
            case FormPart::rank:
                return arg.rank;
            case FormPart::element:
                return arg.element;
            default:
                return 0;
            }
        }
        if (step.helper == "hp_local_is_kind" && step.args[1].kind == K::immediate) {
            const auto arg = read(step.args[0]);
            if (arg.element || arg.record) {
                const auto kind = arg.record ? unsigned(rt::Kind::record) : (arg.element - form_tag) >> 3;
                if (kind < 64)
                    return truth_word(bool(step.args[1].bits & (uint64_t{1} << kind)) !=
                                      bool(step.args[2].bits));
            }
        }
        return 0;
    }

  public:
    explicit FormFacts(size_t count) : facts(count) {}
    void argument(Step& step, Projections& reduced) const {
        if (step.mode != Mode::guarded_env && step.entry != Step::Entry::captured)
            return;
        if (step.pattern != CallPattern::form_left && step.pattern != CallPattern::form_right)
            return;
        if (!read(step.args[step.pattern == CallPattern::form_left ? 1 : 2]).visits)
            return;
        step.proved_form = true;
        // An expanded body already names the original operands. Keep
        // its binding, arity, method identity and call budget checks.
        if (step.mode == Mode::guarded_env)
            step.args[1] = step.args[2] = {};
        ++reduced.arguments;
    }
    void fields(ir::Id id, size_t count, auto member) {
        auto result = FormFact::fields();
        for (size_t i = 0; i < count; ++i)
            if (!result.include(facts.at(member(i))))
                return;
        facts.at(id) = result;
    }
    void observe(ir::Id id, Step& step, Projections& reduced) {
        using namespace rt::transient;
        auto& result = facts.at(id);
        if (step.mode == Mode::invoke) {
            if (auto folded = inspect(step)) {
                step = Step(folded);
                ++reduced.inspections;
            } else if (step.helper == "hp_local_type") {
                // A successful type query returns a primitive form or
                // the owned description of a record. Retain the query.
                result.visits = 1;
            } else if (step.helper == "hp_local_dimension") {
                const auto base = read(step.args[0]);
                result = {1, 0, number_word(1), base.rank == number_word(0) ? base.element : 0};
            }
        }
        if (step.mode == Mode::constant && primitive_form(step.literal))
            result = FormFact::primitive(step.literal);
        if (step.mode == Mode::alias)
            result = read(step.args[0]);
    }
};
} // namespace hap::x64::value_code
