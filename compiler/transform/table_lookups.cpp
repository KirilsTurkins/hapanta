#include "transform/optimize.hpp"
#include "common/byte_query.hpp"
#include "common/sparse_layout.hpp"

namespace hap::transform {
namespace {
using namespace ir;
using K = Arg::Kind;

bool select(const Instruction& op, Id data, Id index) {
    return op.target == "hp_select" && op.args[0].id() == data && op.args[1].id() == index &&
           op.args[2].kind == K::string && op.args[2].text.empty();
}
bool different(const Instruction& op, Id left, Id right) {
    if (op.target == "hp_ne")
        return op.args[0].id() == left && op.args[1].id() == right;
    if (op.target != "hp_byte_query")
        return false;
    const auto query = ByteQuery::read(op.args[4].bits);
    return query.test == BytePredicate::ne && query.use == ByteUse::flags &&
           op.args[0].id() == (query.threshold_left ? left : right) &&
           op.args[1].id() == (query.threshold_left ? right : left);
}

// Match the complete lowered equation, never a package, field or verb
// name. A miss returns the original scalar in a singleton vector. A hit
// returns the exact half-open span delimited by consecutive edges.
SparseLayout sparse_layout(const Function& body) {
    const auto& p = body.code;
    if (p.size() != 21)
        return {};
    auto slot = [&](Id id) -> uint32_t {
        for (size_t i = 0; i < 3; ++i) {
            if (p[i].result == id && p[i].target == "hp_field" && p[i].args[0].id() == 1 &&
                p[i].args[1].kind == K::immediate && (p[i].args[1].bits >> 32) == 3)
                return uint32_t(p[i].args[1].bits);
        }
        return 0;
    };
    const auto keys = p[3].args[0].id(), edges = p[13].args[0].id(), values = p[18].args[0].id();
    const auto index = p[3].result;
    SparseLayout layout{slot(keys), slot(edges), slot(values)};
    if (!layout.valid() || p[3].target != "hp_insert_up" || p[3].args[1].id() != 3 ||
        !select(p[4], keys, index) || !different(p[5], p[4].result, 3) || p[6].target != "hp_guard" ||
        p[6].args[0].id() != p[5].result || p[7].action != Action::jump_unless ||
        p[7].args[0].id() != p[6].result || p[8].target != "hp_push" || p[8].args[0].kind != K::null ||
        p[8].args[1].id() != 3 || p[9].target != "hp_stack" || p[9].args[0].id() != p[8].result ||
        p[10].target != "hp_box" || p[10].args[1].id() != p[9].result || p[11].action != Action::finish ||
        p[11].args[0].id() != p[10].result || p[12].action != Action::label || p[12].target != p[7].target)
        return {};
    if (!select(p[13], edges, index) || p[14].target != "hp_number" || p[14].args[1].text != "1" ||
        p[14].args[2].text != "ℤ" || p[15].target != "hp_add" || p[15].args[0].id() != index ||
        p[15].args[1].id() != p[14].result || !select(p[16], edges, p[15].result) ||
        p[17].target != "hp_range" || p[17].args[0].id() != p[13].result ||
        p[17].args[1].id() != p[16].result || !select(p[18], values, p[17].result) ||
        p[19].target != "hp_box" || p[19].args[1].id() != p[18].result || p[20].action != Action::finish ||
        p[20].args[0].id() != p[19].result)
        return {};
    return layout;
}
} // namespace

void table_lookups(ir::Program& program) {
    // All lexical environments have been packed. Inspect bodies before
    // rewriting any producer, including a lookup inside a mapper.
    std::map<std::string, SparseLayout> plans;
    for (const auto& fn : program.functions)
        if (auto layout = sparse_layout(fn); layout.valid())
            plans.emplace(fn.symbol, layout);
    for (auto& f : program.functions) {
        std::vector<unsigned> users(f.values + 1);
        for (auto& op : f.code)
            for (auto& arg : op.args)
                if (arg.kind == K::value)
                    ++users[arg.id()];
        std::vector<Instruction> code;
        code.reserve(f.code.size());
        for (auto& op : f.code) {
            if (op.target == "hp_select" && !code.empty()) {
                const auto& probe = code.back();
                if ((probe.target == "hp_insert_up" || probe.target == "hp_insert_down") &&
                    select(op, op.args[0].id(), probe.result) && users[probe.result] == 1) {
                    op.target = probe.target == "hp_insert_up" ? "hp_interval_up" : "hp_interval_down";
                    op.args = {probe.args[0], probe.args[1], op.args[0],
                               Arg::str(probe.args[3].text + '\0' + op.args[3].text)};
                    code.pop_back();
                    program.notes.push_back(f.title + "  interval lookup into final values");
                }
            } else if ((op.target == "hp_join_tree" || op.target == "hp_join_fold") &&
                       op.args[0].kind == K::null && op.args[4].text == "boxed" && code.size() >= 2) {
                const auto& map = code[code.size() - 2];
                const auto& params = code.back();
                auto found = f.table_calls.find(map.result);
                if (found != f.table_calls.end() && plans.contains(found->second) &&
                    map.target == "hp_call" && map.args[1].kind == K::null && users[map.result] == 1 &&
                    op.args[1].id() == map.result && params.target == "hp_with" &&
                    params.args[0].kind == K::null && params.args[2].text == "verb" &&
                    params.result == op.args[2].id()) {
                    op.target = op.target == "hp_join_tree" ? "hp_sparse_tree" : "hp_sparse_fold";
                    op.args = {map.args[0],
                               map.args[2],
                               op.args[2],
                               Arg::str(map.args[3].text + '\0' + op.args[3].text),
                               Arg::addr(found->second),
                               Arg::imm(plans.at(found->second).encode())};
                    code.erase(code.end() - 2);
                    program.notes.push_back(f.title + "  sparse expansion into a single vector");
                }
            }
            code.push_back(std::move(op));
        }
        f.code = std::move(code);
        f.table_calls.clear();
    }
}
} // namespace hap::transform
