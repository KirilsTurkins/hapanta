#include "transform/requests.hpp"
#include "transform/equations.hpp"
#include "common/host_calls.hpp"
#include <algorithm>

namespace hap::transform {
namespace {
using namespace equations;
using Block = std::vector<Instruction>;
// The immediate pair can execute directly. A request used more than
// once or carried across an instruction retains its delayed closure.
void immediate_requests(Function& f) {
    if (std::none_of(f.code.begin(), f.code.end(), [](auto& op) { return op.target == "hp_perform"; }))
        return;
    std::vector<unsigned> users(f.values + 1);
    for (auto& op : f.code)
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++users[a.id()];
    Block out;
    out.reserve(f.code.size());
    for (auto& op : f.code) {
        if (op.target == "hp_widen_tag" && !out.empty() &&
            op.args[2].text.starts_with(std::string_view("raw\0", 4))) {
            const auto& prior = out.back();
            if (prior.target == "hp_system_now" && prior.result == op.args[1].id() &&
                users[prior.result] == 1) {
                const auto* api = host::get(prior.args[4].bits);
                if (api && (api->abi == host::Abi::query_i64 || api->abi == host::Abi::store_u64)) {
                    const auto mapper = op.args[0];
                    auto sites = prior.args[3].text + '\0' + prior.args[5].text + '\0' + op.args[3].text +
                                 '\0' + op.args[2].text.substr(4);
                    op.target = "hp_system_widen";
                    op.args = prior.args;
                    op.args[3] = Arg::str(std::move(sites));
                    op.args[5] = mapper;
                    out.pop_back();
                }
            }
        }
        if (op.target == "hp_perform" && !out.empty()) {
            const auto& prior = out.back();
            if ((prior.target == "hp_shared" || prior.target == "hp_call" || prior.target == "hp_system" ||
                 prior.target == "hp_io") &&
                prior.result == op.args[1].id() && users[prior.result] == 1) {
                if (prior.target == "hp_system") {
                    op.target = "hp_system_now";
                    const auto performed = op.args[3];
                    op.args = prior.args;
                    op.args[5] = performed;
                } else if (prior.target == "hp_io") {
                    op.target = "hp_io_now";
                    op.args = {prior.args[2], prior.args[1], prior.args[3], op.args[3]};
                } else if (prior.target == "hp_shared") {
                    op.target = "hp_shared_now";
                    op.args = {prior.args[0], prior.args[1], prior.args[3], op.args[3]};
                } else {
                    op.target = "hp_call_now";
                    op.args = {prior.args[0], prior.args[1], prior.args[2], prior.args[3], op.args[3]};
                }
                out.pop_back();
            }
        }
        out.push_back(std::move(op));
    }
    f.code = std::move(out);
}

struct Rewrite {
    Function* fn;
    size_t at;
    Instruction op;
};
// A transparent effect equation has two unconstrained arguments, no
// postcondition, one captured mapper and a single projected import.
// Never follow an arbitrary callable, overloaded function or request
// that escapes the caller before it is performed.
Node forwarded(const ProgramGraph& graph, Node verb) {
    auto rule = verb.resolve();
    require(rule.is("hp_function"));
    auto signature = rule[2];
    for (auto name : {"effect", "right", "left"}) {
        require(signature.is("hp_with") && signature.label() == name &&
                signature[1].is(name == std::string_view("effect") ? "hp_unit" : "hp_any"));
        signature = signature[0];
    }
    require(!signature && rule[1].is("hp_with") && !rule[1][0]);
    auto& callee = graph.callee(rule);
    require(callee.fn->code.size() == 3);
    auto result = callee[flow::value(callee.fn->code.back(), 0)];
    require(callee.fn->code.back().action == Action::finish && result.is("hp_system_widen") &&
            result[0] == callee[2] && result[1] == callee[3] && result[5].is("hp_field") &&
            result[5][0] == callee[1] && result[5].label() == rule[1].label());
    return result;
}
void projections(const ProgramGraph& graph, Function& f, std::vector<Rewrite>& rewrites) {
    auto& code = f.code;
    if (f.visible || !std::ranges::any_of(code, [](auto& op) { return op.target == "hp_call_now"; }))
        return;
    std::vector<unsigned> users(f.values + 1);
    for (auto& op : code)
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++users[a.id()];
    for (size_t i = 0; i + 3 < code.size(); ++i) {
        auto& call = code[i];
        if (call.target != "hp_call_now" || users[call.result] != 3 || !flow::value(call, 1))
            continue;
        auto& tag = code[i + 1];
        auto& test = code[i + 2];
        auto& value = code[i + 3];
        if (tag.target != "hp_tagged" || users[tag.result] != 1 || flow::value(tag, 0) != call.result ||
            test.action != Action::exit_unless || flow::value(test, 0) != tag.result ||
            flow::value(test, 1) != call.result || value.target != "hp_expect_tag" ||
            flow::value(value, 0) != call.result || tag.args[2].text != value.args[2].text)
            continue;
        try {
            auto imported = forwarded(graph, graph[f.symbol][flow::value(call, 0)]);
            const auto& sites = imported.op().args[3].text;
            auto last = sites.rfind('\0');
            require(last != sites.npos && sites.substr(last + 1) == tag.args[2].text);
            auto use = sites.rfind('\0', last - 1);
            require(use != sites.npos);
            auto op = imported.op();
            op.target = "hp_system_project";
            op.result = value.result;
            op.args[0] = call.args[1];
            op.args[1] = call.args[2];
            op.args[3] = Arg::str(call.args[3].text + '\0' + call.args[4].text + sites.substr(use));
            op.args[5] = call.args[0];
            rewrites.push_back({&f, i, std::move(op)});
        } catch (const Decline&) {
        }
    }
}
} // namespace
void requests(ir::Program& program) {
    for (auto& f : program.functions)
        immediate_requests(f);
    std::vector<Rewrite> rewrites;
    ProgramGraph graph(program);
    for (auto& f : program.functions)
        projections(graph, f, rewrites);
    for (auto it = rewrites.rbegin(); it != rewrites.rend(); ++it) {
        auto& code = it->fn->code;
        auto first = code.begin() + ptrdiff_t(it->at);
        *first = std::move(it->op);
        code.erase(first + 1, first + 4);
    }
    if (!rewrites.empty())
        program.notes.push_back("Forwarded " + std::to_string(rewrites.size()) +
                                " immediate operating system payloads");
}
} // namespace hap::transform
