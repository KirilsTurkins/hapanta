#include "transform/optimize.hpp"

#include <optional>

namespace hap::transform {
// Keep the preceding checked statement intact. The sum observes only
// completed input, so it cannot hide an earlier producer's overflow.
void checked_folds(ir::Program& program) {
    using namespace ir;
    for (auto& f : program.functions)
        for (auto& op : f.code) {
            const auto scan = op.target == "hp_scan_add";
            if ((!scan && op.target != "hp_fold_add") || op.args[0].kind != Arg::Kind::null)
                continue;
            auto found = f.dense.find(op.args[1].id());
            if (found == f.dense.end() || found->second.element != Element::i32 ||
                found->second.shape.size() != 1)
                continue;
            const auto& label = found->second.shape.front().name;
            const auto& axis = op.args[2].text;
            if (!axis.empty() && axis != (label.empty() ? "0" : label))
                continue;
            auto& k = program.kernels.emplace_back();
            k.type = Element::i32;
            k.algorithm = scan ? Algorithm::checked_scan : Algorithm::checked_sum;
            k.monad = true;
            k.symbol = "$checked_" + std::to_string(program.kernels.size());
            op.args[2] = Arg::addr(k.symbol);
            op.target = scan ? "hp_dense_checked_scan_i32" : "hp_dense_checked_sum_i32";
            program.notes.push_back(f.title + "  checked integer reduction → " + k.symbol);
        }
}
namespace {
using namespace ir;
bool checked_map(const Instruction& op) {
    return op.target == "hp_dense_map_i32" || op.target == "hp_dense_map_uniform_i32";
}

// Nodes stay in source statement order. The machine returns a one-based
// node number, so each call can carry its own sites through kernel sharing.
struct Chain {
    Kernel kernel;
    std::map<Id, unsigned> values;
    std::vector<std::string> sites;
    explicit Chain(const Instruction& op) {
        kernel.type = Element::i32;
        kernel.monad = !op.args[0].id();
        kernel.broadcast = op.target == "hp_dense_map_uniform_i32";
    }
    unsigned append(Term term, const std::string& site) {
        const auto id = static_cast<unsigned>(kernel.nodes.size());
        kernel.nodes.push_back(term);
        sites.push_back(site);
        return id;
    }
    unsigned source(Id id, Term term) {
        if (auto it = values.find(id); it != values.end())
            return it->second;
        return values[id] = append(term, {});
    }
    bool extend(const Instruction& op, const Kernel& k) {
        if (kernel.nodes.size() + k.nodes.size() > 96)
            return false;
        // Only the first statement may introduce an input or a shape
        // check. Moving a later shape failure ahead of it is observable.
        if (!values.empty() &&
            ((!k.monad && !values.contains(op.args[0].id())) || !values.contains(op.args[1].id())))
            return false;
        std::vector<unsigned> local;
        for (auto t : k.nodes) {
            if (t.op == Op::left || t.op == Op::right) {
                local.push_back(source(op.args[t.op == Op::right].id(), t));
            } else {
                if (t.op != Op::literal) {
                    t.a = local.at(t.a);
                    if (arity(t.op) >= 2)
                        t.b = local.at(t.b);
                }
                local.push_back(append(t, t.op == Op::literal ? std::string{} : op.args[3].text));
            }
        }
        kernel.result = values[op.result] = local.at(k.result);
        return true;
    }
    std::string locations(const Instruction& shape, const Instruction* fold) const {
        std::string data = shape.args[3].text + '\0';
        if (fold)
            data += fold->args[3].text;
        data += '\0';
        for (auto& site : sites)
            data += site + '\0';
        return data;
    }
};
} // namespace

void checked_chains(ir::Program& program) {
    std::map<std::string, size_t> indices;
    for (size_t i = 0; i < program.kernels.size(); ++i)
        indices.emplace(program.kernels[i].symbol, i);
    for (auto& f : program.functions) {
        std::vector<unsigned> uses(f.values + 1);
        for (auto& op : f.code)
            for (auto& arg : op.args)
                if (arg.kind == Arg::Kind::value)
                    ++uses.at(arg.id());
        std::vector<Instruction> out;
        out.reserve(f.code.size());
        for (size_t i = 0; i < f.code.size(); ++i) {
            auto& first = f.code[i];
            if (!checked_map(first) || !uses[first.result]) {
                out.push_back(std::move(first));
                continue;
            }
            Chain chain(first);
            // Several branches can use the same checked input or an
            // earlier producer. Count every outstanding use, including
            // duplicate operands. Keep the longest prefix for which
            // only the final value can escape. Fault sites stay in
            // statement order, including across independent branches.
            size_t end = i, nodes = 0, pending = 0;
            unsigned result = 0;
            const Instruction* fold = nullptr;
            for (size_t j = i; j < f.code.size(); ++j) {
                auto& op = f.code[j];
                if (op.target == "hp_dense_checked_sum_i32" || op.target == "hp_dense_checked_scan_i32") {
                    if (end == j && pending == 1 && op.args[1].id() == f.code[j - 1].result) {
                        fold = &op;
                        ++end;
                    }
                    break;
                }
                if (!checked_map(op) || !chain.extend(op, program.kernels[indices.at(op.args[2].text)]))
                    break;
                // extend only accepts the first statement's inputs and
                // values produced inside this region.
                for (unsigned a = 0; a < 2; ++a) {
                    const auto id = op.args[a].id();
                    if (id && id != first.args[0].id() && id != first.args[1].id())
                        --pending;
                }
                if (!pending) {
                    end = j + 1;
                    nodes = chain.kernel.nodes.size();
                    result = chain.kernel.result;
                }
                if (!uses[op.result])
                    break;
                pending += uses[op.result];
            }
            if (end <= i + 1) {
                out.push_back(std::move(first));
                continue;
            }
            const auto operation = !fold                                        ? "map"
                                   : fold->target == "hp_dense_checked_sum_i32" ? "sum"
                                                                                : "scan";
            auto& k = chain.kernel;
            k.nodes.resize(nodes);
            k.result = result;
            chain.sites.resize(nodes);
            k.symbol = "$chain_" + std::to_string(program.kernels.size());
            const auto target = std::string("hp_chain_") + operation + "_" + k.input_suffix() + "i32";
            out.push_back({Action::call,
                           f.code[end - 1].result,
                           target,
                           {first.args[0], first.args[1], Arg::addr(k.symbol),
                            Arg::str(chain.locations(first, fold)), fold ? fold->args[2] : Arg{}}});
            k.sites = std::move(chain.sites);
            program.notes.push_back(f.title + "  " + std::to_string(end - i) +
                                    " checked operations, ordered faults, " + operation + " → " + k.symbol);
            program.kernels.push_back(std::move(k));
            i = end - 1;
        }
        f.code = std::move(out);
    }
}
} // namespace hap::transform
