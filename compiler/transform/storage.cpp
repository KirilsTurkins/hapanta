#include "transform/optimize.hpp"
#include "ir/handles.hpp"
#include <algorithm>

namespace hap::transform {
namespace {
using namespace ir;
// Work backwards so a chain like (n ↑ k ↓ data) borrows once through
// all its users. Mixing a read with an escaping use keeps an ordinary
// value. No operations or checks move across a branch or source location.
void borrow_inputs(Function& fn, Program& program) {
    std::vector<unsigned> users(fn.values + 1);
    std::vector<bool> sliced(fn.values + 1), range(fn.values + 1);
    for (const auto& op : fn.code) {
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value)
                ++users[arg.id()];
        const auto& t = op.target;
        if (op.action != Action::call || !op.result)
            continue;
        range[op.result] = t == "hp_range";
        sliced[op.result] = t == "hp_take" || t == "hp_drop" || t == "hp_pack_bytes" ||
                            (t == "hp_select" && range[op.args[1].id()]) ||
                            ((t == "hp_reshape" || t == "hp_ravel") && sliced[op.args[1].id()]);
    }
    unsigned count = 0;
    std::vector<unsigned> reads(users.size());
    for (auto it = fn.code.rbegin(); it != fn.code.rend(); ++it) {
        auto& op = *it;
        if (op.action != Action::call)
            continue;
        if (sliced[op.result] && reads[op.result] && reads[op.result] == users[op.result]) {
            if (op.target == "hp_pack_bytes")
                op.target = "hp_borrow_utf8";
            else
                op.target.insert(3, "borrow_");
            if (op.target != "hp_borrow_ravel" && op.target != "hp_borrow_reshape")
                ++count;
        }
        for (size_t i = 0; i < op.args.size(); ++i)
            if (op.args[i].kind == Arg::Kind::value && reads_slice(op.target, i))
                ++reads[op.args[i].id()];
    }
    if (count)
        program.notes.push_back(fn.title + "  read-only contiguous slices " + std::to_string(count));
}
bool worth_releasing(const Function& fn, const Instruction& op) {
    // Keep tiny constants and scalar calls on the cheap scope cleanup
    // path. Avoid computing an overflowing volume for a symbolic shape.
    if (auto info = fn.dense.find(op.result); info != fn.dense.end()) {
        size_t volume = 1;
        for (auto& axis : info->second.shape) {
            if (axis.length == unknown || axis.length >= 128)
                return true;
            volume *= axis.length;
            if (volume >= 128)
                return true;
        }
        return false;
    }
    const auto& t = op.target;
    if (t == "hp_array_literal")
        return op.args[1].bits >= 1024;
    return t != "hp_shared_now" && t != "hp_call" && t != "hp_call_now" && t != "hp_stack" &&
           t != "hp_perform" && t != "hp_check" && !t.starts_with("hp_dense_sum_") &&
           !t.starts_with("hp_dense_tree_");
}
} // namespace

void storage(ir::Function& fn, ir::Program& program, bool release_arrays) {
    borrow_inputs(fn, program);
    // Run after constant sharing and all fusion. Branches only jump
    // forward. A skipped last use simply leaves cleanup to the scope.
    std::vector<size_t> last(fn.values + 1);
    bool tail = false;
    std::vector<bool> owned(fn.values + 1), release(fn.values + 1);
    std::vector<bool> rules(fn.values + 1), fields(fn.values + 1);
    for (size_t i = 0; i < fn.code.size(); ++i) {
        const auto& op = fn.code[i];
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                last.at(a.id()) = i;
        const auto& t = op.target;
        if (t == "hp_recur")
            tail = true;
        rules[op.result] = t.starts_with("hp_rule_") || t == "hp_function" || t == "hp_guarded_map" ||
                           t == "hp_specialize" || t == "hp_matrix_kernel" || t == "hp_window_kernel" ||
                           t == "hp_sum_kernel" || t == "hp_byte_kernel" || t == "hp_column_rule" ||
                           t == "hp_column_map" || t == "hp_index_rule" || t == "hp_word_kernel" ||
                           t == "hp_countdown_kernel" || t == "hp_tree_kernel" || t == "hp_overload";
        fields[op.result] = t == "hp_with";
        owned.at(op.result) = array_handle(op);
        release.at(op.result) = release_arrays && owned[op.result] && worth_releasing(fn, op);
    }
    const bool prefix = release_arrays && tail && std::any_of(fn.code.begin(), fn.code.end(), [](auto& op) {
                            return op.target == "hp_join" && op.args[0].id() == 2;
                        });
    std::vector<Instruction> code;
    code.reserve(fn.code.size());
    unsigned reused = 0, dropped = 0, extended = 0, grown = 0, updated = 0;
    for (size_t i = 0; i < fn.code.size(); ++i) {
        auto& op = fn.code[i];
        if (op.target == "hp_overload" || op.target == "hp_with") {
            const auto prior = op.args[0].id();
            if (prior && last.at(prior) == i) {
                if (op.target == "hp_overload" && rules[prior]) {
                    op.target = "hp_extend";
                    ++extended;
                }
                if (op.target == "hp_with" && fields[prior]) {
                    op.target = "hp_append_field";
                    ++extended;
                }
            }
        }
        // Reuse is independent of the order of arithmetic. The selected
        // wrapper receives the very same inputs as the allocating call.
        // For projected frames only the second input is always full size.
        auto dead = [&](unsigned arg) {
            const auto& a = op.args[arg];
            return a.kind == Arg::Kind::value && owned.at(a.id()) && last.at(a.id()) == i;
        };
        auto& t = op.target;
        const auto bounds = t.starts_with("hp_bounds_filter_");
        const auto binary = t.starts_with("hp_dense_map_");
        const auto triple = t.starts_with("hp_dense_three_map_");
        const auto project =
            t.starts_with("hp_dense_project_map_") || t.starts_with("hp_dense_project_three_map_");
        // A caller's arguments are borrowed. After a tail jump the
        // dispatcher owns two independent local handles and may transfer
        // one of them on its last use. The runtime checks for sharing.
        const auto first = op.args[0].id();
        if (prefix && first == 2 && t == "hp_lookup") {
            t = "hp_append_lookup";
            program.notes.push_back(fn.title + "  incremental key search in growing loop");
        }
        if (release_arrays && first != op.args[1].id()) {
            if ((t == "hp_update" || t == "hp_update_at") && op.args[1].id() != op.args[2].id()) {
                const auto root = op.args[1].id();
                if (tail && (root == 2 || root == 3) && last[root] == i) {
                    t.insert(3, "tail_");
                    ++updated;
                } else if (dead(1)) {
                    t.insert(3, "consume_");
                    ++updated;
                }
            } else if (tail && t == "hp_join" && (first == 2 || first == 3) && last[first] == i) {
                t = "hp_tail_join";
                ++grown;
            } else if (((t == "hp_take" || t == "hp_drop") && dead(1)) || (t == "hp_join" && dead(0))) {
                t.insert(3, "consume_");
                ++reused;
            }
        }
        if (binary || triple || project || t.starts_with("hp_dense_filter_") || bounds ||
            t.starts_with("hp_dense_iterate_")) {
            const bool left = (binary || triple) && t.find("uniform_") == t.npos &&
                              t.find("two_scalars_") == t.npos && dead(0);
            if (dead(1)) {
                if (bounds)
                    t.replace(10, 6, "reuse");
                else if (binary && left && op.args[0].id() != op.args[1].id())
                    t.replace(0, 9, "hp_reuse_both_");
                else
                    t.replace(0, 9, "hp_reuse_");
                ++reused;
            } else if (left) {
                if (triple)
                    t.replace(0, 15, "hp_reuse_three_left_");
                else
                    t.replace(0, 9, "hp_reuse_left_");
                ++reused;
            } else if (triple && t.find("two_scalars_") == t.npos && dead(4)) {
                t.replace(0, 15, "hp_reuse_three_last_");
                ++reused;
            }
        }
        // Keep the new result in RAX through a single cleanup call.
        // hp_retire skips any input returned in place. A later use
        // through a different owning handle has its own reference.
        Instruction after{Action::call, op.result, "hp_retire"};
        size_t count = 0;
        if (op.action == Action::call && op.target != "hp_recur" && op.target != "hp_guard" &&
            op.target != "hp_tagged") {
            for (const auto& a : op.args)
                if (a.kind == Arg::Kind::value && last.at(a.id()) == i && count < 3 && release.at(a.id())) {
                    after.args.at(++count) = a;
                    release[a.id()] = false;
                    ++dropped;
                }
        }
        if (count) {
            op.result = ++fn.values;
            after.args[0] = Arg::value(op.result);
            // The producer has a fresh identity. The old identity now
            // denotes the cleanup alias, which is not a call site.
            if (op.target == "hp_call") {
                if (auto call = fn.direct_calls.extract(after.result)) {
                    call.key() = op.result;
                    fn.direct_calls.insert(std::move(call));
                }
            }
        }
        code.push_back(std::move(op));
        if (count)
            code.push_back(std::move(after));
    }
    fn.code = std::move(code);
    const auto stable = ir::stable_records(fn);
    for (auto& op : fn.code)
        if (op.target == "hp_field" && stable[op.args[0].id()])
            op.target = "hp_read_field";
    if (extended)
        program.notes.push_back(fn.title + "  guarded extension of " + std::to_string(extended) +
                                " private records or equation sets");
    if (reused)
        program.notes.push_back(fn.title + "  guarded buffer reuse at " + std::to_string(reused) +
                                (reused == 1 ? " last use" : " last uses"));
    if (grown)
        program.notes.push_back(fn.title + "  growing loop arguments " + std::to_string(grown));
    if (updated)
        program.notes.push_back(fn.title + "  last-use view updates " + std::to_string(updated));
    if (dropped)
        program.notes.push_back(fn.title + "  early release of " + std::to_string(dropped) +
                                (dropped == 1 ? " handle" : " handles"));
}
} // namespace hap::transform
