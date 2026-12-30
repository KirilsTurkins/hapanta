#include "transform/optimize.hpp"
#include "transform/requests.hpp"
#include "transform/bytes.hpp"
#include "transform/captures.hpp"
#include "transform/records.hpp"
#include "transform/index_projection.hpp"
#include "transform/record_values.hpp"
#include "transform/ordered_lookup.hpp"
#include "transform/cell_vectors.hpp"

#include <algorithm>
#include <map>
#include <tuple>

namespace hap::transform {
namespace {
using namespace ir;
using Block = std::vector<Instruction>;
bool constant(const Instruction& op) {
    return op.target == "hp_array_literal" || op.target == "hp_number" || op.target == "hp_text" ||
           op.target == "hp_flag" || op.target == "hp_unit" || op.target == "hp_form";
}
// Only merge total immutable constructors, never array builders, requests
// or a checked operation. A guard ends a region of guaranteed execution.
unsigned constants(Function& f) {
    using Part = std::tuple<Arg::Kind, uint64_t, std::string>;
    using Key = std::pair<std::string, std::array<Part, 3>>;
    std::map<Key, Id> intern;
    std::vector<Id> aliases(f.values + 1);
    Block next;
    unsigned count = 0;
    for (auto& op : f.code) {
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value && aliases.at(a.id()))
                a = Arg::value(aliases[a.id()]);
        if (op.action != Action::call)
            intern.clear();
        else if (constant(op)) {
            Key key;
            key.first = op.target;
            for (size_t j = 0; j < 3; ++j) {
                auto& a = op.args[j];
                key.second[j] = {a.kind, a.bits, a.text};
            }
            auto [it, fresh] = intern.try_emplace(std::move(key), op.result);
            if (!fresh) {
                aliases[op.result] = it->second;
                ++count;
                continue;
            }
        }
        next.push_back(std::move(op));
    }
    f.code = std::move(next);
    return count;
}

Id keys(const Instruction& op) {
    const auto& t = op.target;
    if (t == "hp_firsts" || t == "hp_unique" || t == "hp_classify" || t == "hp_occurrences" ||
        t == "hp_groups")
        return op.args[1].id();
    if (t.starts_with("hp_group_") || t == "hp_by_key")
        return op.args[0].id();
    return 0;
}
// (⊒ keys) ⍳ 1 asks only for the first repeated item. A previously
// constructed search closure over exactly this SSA value can populate
// its reusable index in the same visit. No array of ordinals escapes.
void repeated_key(Function& fn, Program& program) {
    std::vector<unsigned> users(fn.values + 1);
    std::vector<Id> index(fn.values + 1);
    for (auto& op : fn.code)
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++users[arg.id()];
    Block out;
    out.reserve(fn.code.size());
    for (auto& op : fn.code) {
        if (op.target == "hp_index_rule")
            index[op.args[1].id()] = op.result;
        if (op.target == "hp_lookup" && out.size() >= 2) {
            const auto& one = out[out.size() - 2];
            const auto& count = out.back();
            if (one.target == "hp_number" && one.args[2].text == "ℤ" && one.args[1].text == "1" &&
                count.target == "hp_occurrences" && op.args[0].id() == count.result &&
                op.args[1].id() == one.result && users[one.result] == 1 && users[count.result] == 1) {
                auto search = index[count.args[1].id()];
                op.target = "hp_first_duplicate";
                op.args = {search ? Arg::value(search) : Arg{}, count.args[1], Arg{}, count.args[3]};
                out.resize(out.size() - 2);
                program.notes.push_back(fn.title + (search ? "  first duplicate with shared search index"
                                                           : "  first duplicate without ordinal array"));
            }
        }
        out.push_back(std::move(op));
    }
    fn.code = std::move(out);
}
void share_keys(Function& f, Program& program) {
    Block rewritten;
    for (size_t start = 0; start < f.code.size();) {
        size_t end = start;
        std::map<Id, unsigned> uses;
        std::map<Id, Id> plans;
        std::map<Id, unsigned> detail;
        while (end < f.code.size() && f.code[end].action == Action::call) {
            if (auto key = keys(f.code[end])) {
                ++uses[key];
                const auto& target = f.code[end].target;
                const auto need = target == "hp_occurrences"                       ? 2u
                                  : target == "hp_firsts" || target == "hp_unique" ? 0u
                                                                                   : 1u;
                detail[key] = std::max(detail[key], need);
            }
            ++end;
        }
        for (size_t i = start; i < end; ++i) {
            auto& op = f.code[i];
            auto key = keys(op);
            if (key && uses[key] >= 2) {
                auto& plan = plans[key];
                if (!plan) {
                    plan = ++f.values;
                    const auto build = detail[key] == 2   ? "hp_key_plan"
                                       : detail[key] == 1 ? "hp_key_rows"
                                                          : "hp_key_labels";
                    rewritten.push_back(
                        {Action::call, plan, build, {Arg::value(key), Arg{}, Arg{}, op.args[3]}});
                    program.notes.push_back(f.title + "  shared classification for " +
                                            std::to_string(uses[key]) + " uses");
                }
                if (op.target == "hp_by_key")
                    op.target = "hp_by_plan";
                if (op.target.starts_with("hp_group_") && op.target != "hp_group_values")
                    op.target = "hp_" + op.target.substr(9) + "_plan";
                op.args[op.target == "hp_group_values" ? 2 : 0] = Arg::value(plan);
            }
            rewritten.push_back(std::move(op));
        }
        if (end < f.code.size())
            rewritten.push_back(std::move(f.code[end++]));
        start = end;
    }
    f.code = std::move(rewritten);
}
} // namespace
namespace {
void share_kernels(Program& program) {
    // Fault locations live at the call site. Only the instruction graph,
    // type, and calling convention decide whether two bodies can be shared.
    using Node = std::tuple<Op, unsigned, unsigned, uint64_t, unsigned>;
    using Key = std::tuple<Element, Algorithm, bool, unsigned, unsigned, std::vector<Node>, Predicate,
                           Predicate, Combine, bool, Third, bool, bool>;
    std::map<Key, std::string> bodies;
    std::map<std::string, std::string> remap;
    std::vector<Kernel> emitted;
    for (auto& k : program.kernels) {
        if (!k.visible) {
            Key key{k.type,    k.algorithm, k.monad, k.width,    k.result,      {}, k.predicate, k.second,
                    k.combine, k.broadcast, k.third, k.encoding, k.replay_first};
            for (auto& n : k.nodes)
                std::get<5>(key).emplace_back(n.op, n.a, n.b, n.bits, n.c);
            auto [it, fresh] = bodies.try_emplace(std::move(key), k.symbol);
            if (!fresh) {
                remap.emplace(k.symbol, it->second);
                continue;
            }
        }
        emitted.push_back(std::move(k));
    }
    program.kernels = std::move(emitted);
    using ByteKey = std::tuple<ByteMode, unsigned, unsigned, std::vector<uint8_t>, std::string>;
    std::map<ByteKey, std::string> maps;
    std::erase_if(program.byte_maps, [&](const auto& k) {
        if (k.visible)
            return false;
        ByteKey key{k.mode, k.input_bytes, k.digit_bits, k.widths, k.table};
        auto [it, fresh] = maps.try_emplace(std::move(key), k.symbol);
        if (!fresh)
            remap.emplace(k.symbol, it->second);
        return !fresh;
    });
    using LoopKey = std::pair<std::string, std::vector<Step>>;
    std::map<LoopKey, std::string> loops;
    std::erase_if(program.recurrences, [&](const auto& k) {
        if (k.visible)
            return false;
        auto [it, fresh] = loops.try_emplace(LoopKey{k.layout(), k.code}, k.symbol);
        if (!fresh)
            remap.emplace(k.symbol, it->second);
        return !fresh;
    });
    if (remap.empty())
        return;
    for (auto& f : program.functions)
        for (auto& op : f.code)
            for (auto& arg : op.args) {
                if (arg.kind == Arg::Kind::address) {
                    if (auto it = remap.find(arg.text); it != remap.end())
                        arg.text = it->second;
                }
            }
    for (auto& s : program.notes) {
        auto sep = s.find_last_of(' ');
        if (sep == s.npos)
            continue;
        auto it = remap.find(s.substr(sep + 1));
        if (it != remap.end())
            s = s.substr(0, sep + 1) + it->second + " (shared)";
    }
    program.notes.push_back("Shared " + std::to_string(remap.size()) + " equivalent kernel bodies");
}
} // namespace
void optimize(ir::Program& program, bool release_arrays, bool hardware_avx2, ir::KernelSupport kernels) {
    program.optimized = true;
    if (program.literal_arrays)
        program.notes.push_back("Packed " + std::to_string(program.literal_arrays) +
                                " array literals into read-only data");
    for (auto& f : program.functions)
        if (auto count = record_values::literal_names(f))
            program.notes.push_back(f.title + "  constant field names=" + std::to_string(count));
    requests(program);
    const bool full = kernels.complete();
    if (full) {
        statistics_pass(program);
        order_queries(program);
        ordered_edits(program);
    }
    text_maps(program);
    if (full) {
        text_rows(program);
        frontiers(program);
        cyclic_counts(program);
        modular_sums(program);
        native_loops(program);
        if (hardware_avx2)
            product_norms(program);
    }
    expand_chunks(program);
    if (full)
        outer_products(program);
    structural(program);
    if (full) {
        selection(program);
        ordering(program);
    }
    windows(program);
    runs(program);
    if (full)
        checked_folds(program);
    ranges(program);
    fold_records(program);
    if (full)
        integer_products(program);
    regions(program, kernels);
    if (full) {
        checked_chains(program);
        gram_matrices(program);
    }
    prune(program);
    if (full)
        segments(program);
    numeric_buffers(program);
    text_blocks(program);
    block_shapes(program);
    binary_layouts(program);
    exact_measures(program);
    if (full)
        cycles(program);
    pack_captures(program);
    table_lookups(program);
    bounded_reads(program);
    for (auto& k : program.kernels)
        arithmetic(k, true);
    share_kernels(program);
    unsigned reusable = 0;
    for (auto& f : program.functions) {
        index_projection(f, program);
        repeated_key(f, program);
        record_values::construct(f);
        ordered_lookup(f, program);
        cell_vectors(f, program);
        cell_reads(f);
        reusable += constants(f);
        share_keys(f, program);
        storage(f, program, release_arrays);
        scalar_branches(f);
        record_values::tags(f);
    }
    if (reusable)
        program.notes.push_back("Reused " + std::to_string(reusable) + " immutable constants");
}
} // namespace hap::transform
