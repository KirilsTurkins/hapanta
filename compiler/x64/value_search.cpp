#include "x64/value_uses.hpp"
#include "common/byte_edge.hpp"

namespace hap::x64::value_code {
namespace {
using namespace ir;
using K = Arg::Kind;
using Mode = Step::Mode;

// A selected position can stay in a signed word until a use observes
// the result as a record. Tagged -1 is distinct from a helper decline.
std::string_view search_method(const Step& step) {
    if (step.mode != Mode::invoke)
        return {};
    if (step.helper == "hp_local_lookup")
        return "hp_local_find";
    if (step.helper == "hp_local_reverse_lookup")
        return "hp_local_find_reverse";
    if (step.helper == "hp_local_pattern_first")
        return "hp_local_find_pattern";
    if (step.helper == "hp_local_byte_edge" && step.args[2].kind == K::immediate &&
        !ByteEdge::read(step.args[2].bits).unwrapped)
        return "hp_local_find_edge";
    return {};
}

enum class Read { escapes, absent, present, value, optional };
struct Use {
    size_t at;
    Read how;
    Id id;
};
struct Search {
    std::string_view method;
    std::vector<Use> uses;
};

// A comparison to the exact one-field value is interchangeable with
// the absence test only for these producers. An arbitrary record with
// an "absent" field may carry additional members or another payload.
bool absent_literal(const Arg& arg, const Steps& steps, std::span<const size_t> origins) {
    if (arg.kind != K::value || origins[arg.id()] == steps.size())
        return false;
    const auto& row = steps[origins[arg.id()]];
    const auto& value = row.args[0];
    if (row.helper != "hp_local_fields_1" || row.args[2].text != "\006absent" || value.kind != K::value ||
        origins[value.id()] == steps.size())
        return false;
    const auto& payload = steps[origins[value.id()]];
    return payload.mode == Mode::constant && payload.literal == rt::transient::nothing;
}
Read observation(const Step& step, size_t input, const Steps& steps, std::span<const size_t> origins) {
    if (step.mode != Mode::invoke)
        return Read::escapes;
    const auto& op = step.helper;
    if (input < 2 && (op == "hp_local_same" || op == "hp_local_different") &&
        absent_literal(step.args[1 - input], steps, origins))
        return op == "hp_local_same" ? Read::absent : Read::present;
    if (input || step.args[2].kind != K::string)
        return Read::escapes;
    const auto& key = step.args[2].text;
    if (op == "hp_local_has" || op == "hp_local_tagged") {
        if (key == "absent")
            return Read::absent;
        if (key == "found")
            return Read::present;
    }
    if (key == "found") {
        if (op == "hp_local_field" || op == "hp_local_read_tag")
            return Read::value;
        if (op == "hp_local_optional")
            return Read::optional;
    }
    return Read::escapes;
}
} // namespace

unsigned scalar_searches(Steps& steps, std::span<const size_t> origins) {
    std::map<size_t, Search> pending;
    for (size_t i = 0; i < steps.size(); ++i)
        if (auto method = search_method(steps[i]); !method.empty())
            pending.emplace(i, Search{method, {}});
    inspect_uses(steps, origins, pending, [&](Search& search, size_t i, size_t k) {
        const auto& step = steps[i];
        auto how = observation(step, k, steps, origins);
        if (how == Read::escapes)
            return false;
        search.uses.push_back({i, how, step.args[k].id()});
        return true;
    });
    unsigned count = 0;
    for (const auto& [index, search] : pending) {
        if (search.uses.empty())
            continue;
        steps[index].helper = search.method;
        ++count;
        for (auto [at, how, id] : search.uses) {
            auto& step = steps[at];
            step = Step{};
            step.args[0] = Arg::value(id);
            if (how == Read::value || how == Read::optional) {
                step.mode = Mode::offset;
                step.literal = how == Read::optional ? rt::transient::nothing : 0;
            } else {
                step.mode = Mode::invoke;
                step.helper = how == Read::absent ? "hp_local_same" : "hp_local_different";
                step.args[1] = Arg::imm(rt::transient::number_word(-1));
            }
        }
    }
    return count;
}
} // namespace hap::x64::value_code
