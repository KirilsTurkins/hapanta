#include "x64/value_plan.hpp"
#include "x64/value_forms.hpp"
#include "x64/value_uses.hpp"
#include "common/value_field.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

namespace hap::x64::value_code {
namespace {
using namespace ir;
using K = Arg::Kind;
using Mode = Step::Mode;

std::string_view take_key(std::string_view& rest) {
    if (rest.empty() || static_cast<uint8_t>(rest.front()) >= rest.size())
        throw std::logic_error("incomplete compact record descriptor");
    auto n = static_cast<uint8_t>(rest.front());
    rest.remove_prefix(1);
    auto key = rest.substr(0, n);
    rest.remove_prefix(n);
    return key;
}

// Both constructor encodings refer to operands in field-name order.
// Wide records have a prefix of logical slot numbers until assign().
struct Constructor {
    const Step& step;
    size_t count = 0;
    std::string_view names, slots;

    explicit Constructor(const Step& op) : step(op) {
        if (op.mode == Mode::gather && op.helper == "hp_local_fields") {
            count = op.args[2].bits;
            auto descriptor = std::string_view(op.args[1].text);
            slots = descriptor.substr(0, count);
            names = descriptor.substr(count);
        } else if (op.mode == Mode::invoke && op.helper.starts_with("hp_local_fields_")) {
            count = op.helper.back() - '0';
            names = op.args[2].text;
        }
    }

    Id at(size_t i) const {
        if (!slots.empty())
            return static_cast<uint8_t>(slots[i]);
        const auto& arg = step.member(i);
        if (arg.kind != K::value)
            throw std::logic_error("unexpected compact record member");
        return arg.id();
    }
    Id member(std::string_view key) const {
        auto rest = names;
        for (size_t i = 0; i < count; ++i)
            if (take_key(rest) == key)
                return at(i);
        return 0;
    }
};

std::optional<size_t> field_operand(const Step& step) {
    if (step.mode != Mode::invoke)
        return {};
    if (step.helper == "hp_local_field_count")
        return 1;
    if (step.helper == "hp_local_field" || step.helper == "hp_local_has" ||
        step.helper == "hp_local_optional" || step.helper == "hp_local_tagged")
        return 0;
    return {};
}

bool project(Step& step, const Constructor& record) {
    if (!record.count &&
        !(record.step.mode == Mode::constant && record.step.literal == rt::transient::nothing))
        return false;
    if (step.helper == "hp_local_field_count") {
        step = Step(rt::transient::number_word(static_cast<int64_t>(record.count)));
        return true;
    }
    const auto& key = step.args[2];
    if (key.kind != K::string || key.text.find('\0') != key.text.npos)
        return false;
    const auto id = record.member(key.text);
    if (step.helper == "hp_local_has" || step.helper == "hp_local_tagged") {
        const auto match = id && (step.helper == "hp_local_has" || record.count == 1);
        step = Step(rt::transient::truth_word(match));
    } else if (id) {
        step = Step{};
        step.mode = Mode::alias;
        step.args[0] = Arg::value(id);
    } else if (step.helper == "hp_local_optional")
        step = Step(rt::transient::nothing);
    else
        return false; // An actual missing-field read must still fault.
    return true;
}

// Each private return of an expanded leaf leaves one word in RAX.
// When the caller asks only for one field, each arm can yield that
// word directly. A missing required field keeps the original join.
struct JoinedRow {
    std::vector<size_t> exits;
    std::optional<size_t> read;
};

unsigned branch_results(const Function& fn, Steps& steps, std::span<const size_t> origins) {
    std::map<size_t, JoinedRow> pending;
    std::vector<size_t> exits;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& op = fn.code[i];
        if (op.action == Action::finish && !op.target.empty())
            exits.push_back(i);
        if (steps[i].mode != Mode::join)
            continue;
        // Only the inliner creates joins. Each follows its private
        // merge label and the last incoming return falls through.
        if (i >= 2 && !exits.empty() && exits.back() == i - 2 && fn.code[i - 1].action == Action::label &&
            std::ranges::all_of(exits, [&](auto at) { return fn.code[at].target == fn.code[i - 1].target; }))
            pending[i].exits.swap(exits);
        exits.clear();
    }
    inspect_uses(steps, origins, pending, [&](JoinedRow& row, size_t i, size_t k) {
        if (row.read || field_operand(steps[i]) != k)
            return false;
        row.read = i;
        return true;
    });
    unsigned count = 0;
    for (const auto& [join, row] : pending) {
        if (!row.read)
            continue;
        auto& reader = steps[*row.read];
        std::vector<Arg> answers;
        for (auto exit : row.exits) {
            const auto& source = steps[exit].args[0];
            if (source.kind != K::value || origins[source.id()] >= exit)
                break;
            auto query = reader;
            if (!project(query, Constructor(steps[origins[source.id()]])))
                break;
            answers.push_back(query.mode == Mode::alias ? query.args[0] : Arg::imm(query.literal));
        }
        if (answers.size() != row.exits.size())
            continue;
        for (size_t j = 0; j < answers.size(); ++j)
            steps[row.exits[j]].args[0] = answers[j];
        reader = Step{};
        reader.mode = Mode::alias;
        reader.args[0] = Arg::value(fn.code[join].result);
        ++count;
    }
    return count;
}

// Remove only total constructors and moves. Every expression producing
// a member stays in its original position, including checked arithmetic
// on an unused field. A recovery input counts as a use of the full row.
void release_unused(const Function& fn, Steps& steps) {
    std::vector<bool> live(fn.values + 1);
    for (size_t i = steps.size(); i-- > 0;) {
        auto& step = steps[i];
        const auto id = fn.code[i].result;
        if (id && !live.at(id) && (step.mode == Mode::alias || Constructor(step).count)) {
            step = Step{};
            step.mode = Mode::skip;
            continue;
        }
        for (const auto& arg : step.args)
            if (arg.kind == K::value)
                live.at(arg.id()) = true;
        for (auto input : step.inputs())
            live.at(static_cast<uint8_t>(input)) = true;
    }
}
// Run after structural projection. Until this point constructors keep
// the original length-prefixed names used by the grouping pass.
void encode_keys(Step& step) {
    using namespace rt::transient;
    if (step.mode == Mode::invoke && (step.helper == "hp_local_field" || step.helper == "hp_local_has" ||
                                      step.helper == "hp_local_optional")) {
        if (step.args[2].kind != K::string)
            throw std::logic_error("missing record key");
        step.args[1] = Arg::imm(field_code(step.args[2].text));
        return;
    }
    const Constructor fields(step);
    if (!fields.count)
        return;
    std::string packed(fields.slots);
    auto names = fields.names;
    for (size_t i = 0; i < fields.count; ++i) {
        auto name = take_key(names);
        auto code = field_code(name);
        packed.append(reinterpret_cast<const char*>(&code), sizeof(code));
        if (code & full_name)
            packed.append(name);
    }
    if (!names.empty())
        throw std::logic_error("trailing record key bytes");
    // Both inline and helper constructors consume the same descriptor.
    // The full spelling of each long key follows its code.
    if (step.mode == Mode::invoke && fields.count <= 4) {
        step.mode = Mode::record;
        step.literal = fields.count;
    }
    step.args[step.mode == Mode::gather ? 1 : 2].text = std::move(packed);
}

// A comparison is the only observer of these short constructors.
// Leave every member expression at its original program point. Even a
// mismatched key must not hide a fault or move work across a request.
struct RecordMatch {
    std::optional<size_t> comparison;
    size_t side = 0;
};

unsigned match_records(Steps& steps, std::span<const size_t> origins) {
    std::map<size_t, RecordMatch> candidates;
    for (size_t i = 0; i < steps.size(); ++i)
        if (Constructor row(steps[i]); row.count && row.count <= 2)
            candidates.try_emplace(i);
    inspect_uses(steps, origins, candidates, [&](RecordMatch& match, size_t i, size_t k) {
        auto& step = steps[i];
        if (match.comparison || k > 1 || step.mode != Mode::invoke ||
            (step.helper != "hp_local_same" && step.helper != "hp_local_different"))
            return false;
        match.comparison = i;
        match.side = k;
        return true;
    });

    unsigned count = 0;
    std::vector<bool> handled(steps.size());
    for (const auto& [index, use] : candidates) {
        if (!use.comparison || handled[*use.comparison])
            continue;
        handled[*use.comparison] = true;
        auto& test = steps[*use.comparison];
        const bool different = test.helper == "hp_local_different";
        const auto other = test.args[1 - use.side];
        const Constructor row(steps[index]);
        auto read = [](const Constructor& row, size_t i) { return Arg::value(row.at(i)); };
        auto peer = other.kind == K::value ? origins[other.id()] : steps.size();
        if (candidates.contains(peer)) {
            const Constructor second(steps[peer]);
            if (row.count != second.count || (row.count == 1 && row.names != second.names)) {
                test = Step(rt::transient::truth_word(different));
                ++count;
                continue;
            }
            if (row.names == second.names) {
                // Constructors may have been evaluated right to left.
                // Preserve the comparator's left-to-right key walk.
                const auto& left = use.side == 0 ? row : second;
                const auto& right = use.side == 0 ? second : row;
                if (row.count == 1) {
                    test.args = {read(left, 0), read(right, 0)};
                } else {
                    test.helper = "hp_local_match_pair";
                    test.args = {read(left, 0),  read(right, 0),     read(left, 1), {},
                                 read(right, 1), Arg::imm(different)};
                }
                ++count;
                continue;
            }
        }
        // Keep one live row as the data argument. Only its private
        // counterpart becomes a static key descriptor and one or two
        // arguments to the comparison.
        const auto first = read(row, 0), last = row.count == 2 ? read(row, 1) : Arg::imm(0);
        auto& source = steps[index];
        encode_keys(source);
        std::string keys{static_cast<char>(row.count), static_cast<char>(different)};
        keys += source.args[2].text;
        test.helper = "hp_local_match_fields";
        test.args = {other, first, Arg::str(std::move(keys)), {}, last};
        source = Step{};
        source.mode = Mode::skip;
        ++count;
    }
    return count;
}
} // namespace

Projections project_records(const Function& fn, Steps& steps) {
    const auto missing = steps.size();
    std::vector<size_t> origins(fn.values + 1, missing);
    Projections reduced;
    FormFacts forms(fn.values + 1);
    for (size_t i = 0; i < steps.size(); ++i) {
        auto& step = steps[i];
        const auto id = fn.code[i].result;
        forms.argument(step, reduced);
        if (!id)
            continue;
        if (auto operand = field_operand(step)) {
            const auto& input = step.args[*operand];
            const auto at = input.kind == K::value ? origins.at(input.id()) : missing;
            if (at != missing && project(step, Constructor(steps[at])))
                ++reduced.fields;
        }
        if (Constructor row(step); row.count)
            forms.fields(id, row.count, [&](size_t index) { return row.at(index); });
        else
            forms.observe(id, step, reduced);
        const auto& x = step.args[0];
        origins.at(id) = step.mode == Mode::alias && x.kind == K::value ? origins.at(x.id()) : i;
    }
    reduced.branches = branch_results(fn, steps, origins);
    reduced.searches = scalar_searches(steps, origins);
    reduced.matches = match_records(steps, origins);
    if (reduced.matches || reduced.fields || reduced.branches || reduced.searches || reduced.arguments ||
        reduced.inspections)
        release_unused(fn, steps);
    for (auto& step : steps)
        encode_keys(step);
    return reduced;
}
} // namespace hap::x64::value_code
