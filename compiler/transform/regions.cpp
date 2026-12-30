#include "transform/optimize.hpp"
#include "transform/operation.hpp"
#include "common/projection.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <stdexcept>

namespace hap::transform {
namespace {
using namespace ir;
enum class Role { other, literal, arithmetic, sum, tree, minimum, maximum, matrix, axis_sum, axis_scan };
struct Node {
    Role role{};
    Op op{};
    size_t producer = SIZE_MAX;
    size_t callee = SIZE_MAX;
    size_t user = SIZE_MAX;
    bool shared = false;
    size_t group{};
    std::optional<Dense> type;
};

std::string suffix(Element e) {
    return e == Element::i32 ? "i32" : e == Element::f32 ? "f32" : "f64";
}

// A named subsequence can repeat over any missing dimensions. Checked
// arrays still require matching frames because fault indices are global.
std::optional<Dense> merged(const Dense& x, const Dense& y) {
    if (x.element != y.element)
        return {};
    if (x.element == Element::i32 && !x.shape.empty() && !y.shape.empty() && x.shape.size() != y.shape.size())
        return {};
    try {
        return Dense{x.element, agree(x.shape, y.shape)};
    } catch (const std::invalid_argument&) {
        return {};
    }
}
using Methods = std::map<std::string, size_t, std::less<>>;
void classify(const Instruction& op, Node& n, const std::vector<Node>& nodes, const Methods& methods) {
    if (op.target == "hp_number") {
        const auto& type = op.args[2].text;
        if (type != "f32" && type != "f64" && type != "i32")
            return;
        n.role = Role::literal;
        n.type = Dense{type == "f32" ? Element::f32 : type == "f64" ? Element::f64 : Element::i32, {}};
        return;
    }
    if (op.args[1].kind != Arg::Kind::value)
        return;
    const auto& right = nodes.at(op.args[1].id()).type;
    if (!right)
        return;
    const bool dyad = op.args[0].kind == Arg::Kind::value;
    if (!dyad && op.args[0].kind != Arg::Kind::null)
        return;
    const auto& left = dyad ? nodes.at(op.args[0].id()).type : right;
    if (!left || left->element != right->element || (left->shape.empty() && right->shape.empty()))
        return;
    if (op.target == "hp_contract" && dyad && right->element != Element::i32 && !left->shape.empty() &&
        !right->shape.empty()) {
        n.role = Role::matrix;
        return;
    }
    if ((op.target == "hp_fold_add" || op.target == "hp_tree_add" || op.target == "hp_fold_min" ||
         op.target == "hp_fold_max") &&
        !dyad && right->element != Element::i32 && right->shape.size() == 1) {
        const auto& axis = op.args[2].text;
        const auto& label = right->shape.front().name;
        if (axis.empty() || axis == (label.empty() ? "0" : label))
            n.role = op.target == "hp_tree_add"   ? Role::tree
                     : op.target == "hp_fold_min" ? Role::minimum
                     : op.target == "hp_fold_max" ? Role::maximum
                                                  : Role::sum;
        return;
    }
    if (!dyad && right->element != Element::i32 && !right->shape.empty() &&
        (op.target == "hp_fold_add" || op.target == "hp_scan_add")) {
        try {
            (void)axis_index(right->shape, op.args[2].text);
            n.role = op.target == "hp_fold_add" ? Role::axis_sum : Role::axis_scan;
        } catch (const std::invalid_argument&) {
            // Leave a dynamic axis error at its original source location.
        }
        return;
    }
    const auto frame = merged(*left, *right);
    if (!frame)
        return;
    if (op.target.starts_with("hp_dense_map_")) {
        auto it = methods.find(op.args[2].text);
        if (it == methods.end() || right->element == Element::i32)
            return;
        n.callee = it->second;
        n.role = Role::arithmetic;
        n.type = frame;
        return;
    }
    const auto operation = arithmetic_operation(op.target);
    if (!operation || !allowed_arithmetic(right->element, *operation))
        return;
    n.type = frame;
    n.role = Role::arithmetic;
    n.op = *operation;
}

std::vector<Node> analyze(const Function& f, const Methods& methods) {
    std::vector<Node> nodes(f.values + 1);
    for (const auto& [id, data] : f.dense)
        nodes.at(id).type = data;
    size_t group = 0;
    for (size_t i = 0; i < f.code.size(); ++i) {
        auto& op = f.code[i];
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value) {
                auto& child = nodes.at(a.id());
                if (child.user != SIZE_MAX && child.user != i)
                    child.shared = true;
                child.user = i;
            }
        if (op.action != Action::call) {
            ++group;
            continue;
        }
        auto& n = nodes.at(op.result);
        n.producer = i;
        n.group = group;
        classify(op, n, nodes, methods);
        // Keep the entire first checked statement before the next, even
        // when they have only one consumer. A scalar cell body instead has
        // per-cell fault order and uses the equation specialization pass.
        if (n.role != Role::literal && (n.role != Role::arithmetic || n.type->element == Element::i32))
            ++group;
    }
    return nodes;
}

struct Region {
    const Function& fn;
    const std::vector<Node>& nodes;
    size_t group;
    std::set<size_t> steps;
    std::vector<Id> inputs;
    std::map<Id, unsigned> terms;
    Kernel kernel;
    Arg origin;
    Region(const Function& f, const std::vector<Node>& info, size_t g) : fn(f), nodes(info), group(g) {}

    void collect(size_t i, bool expand, unsigned depth = 0) {
        if (!steps.insert(i).second)
            return;
        for (unsigned j = 0; j < 2; ++j) {
            const auto arg = fn.code[i].args[j].id();
            if (!arg)
                continue;
            const auto& child = nodes[arg];
            if (child.role == Role::literal)
                continue;
            if (expand && child.role == Role::arithmetic && !child.shared && child.user == i &&
                child.group == group && steps.size() < 96 && depth < 48) {
                collect(child.producer, true, depth + 1);
            } else if (std::find(inputs.begin(), inputs.end(), arg) == inputs.end())
                inputs.push_back(arg);
        }
    }
    unsigned term(Term t) {
        const auto found = std::find(kernel.nodes.begin(), kernel.nodes.end(), t);
        if (found != kernel.nodes.end()) {
            ++kernel.eliminated;
            return static_cast<unsigned>(found - kernel.nodes.begin());
        }
        kernel.nodes.push_back(t);
        return static_cast<unsigned>(kernel.nodes.size() - 1);
    }
    unsigned value(Id id) {
        if (nodes[id].role == Role::literal)
            return term({Op::literal, 0, 0, fn.code[nodes[id].producer].args[0].bits});
        return terms.at(id);
    }
    unsigned expand(const Kernel& callee, Id a, unsigned b) {
        if (callee.type != kernel.type || callee.monad != !a || callee.algorithm != Algorithm::map)
            throw std::logic_error("inconsistent inlined kernel signature");
        std::vector<unsigned> ids;
        for (auto node : callee.nodes) {
            if (node.op == Op::left)
                ids.push_back(value(a));
            else if (node.op == Op::right)
                ids.push_back(b);
            else {
                if (node.op > Op::literal) {
                    node.a = ids.at(node.a);
                    if (arity(node.op) >= 2)
                        node.b = ids.at(node.b);
                    if (arity(node.op) == 3)
                        node.c = ids.at(node.c);
                }
                ids.push_back(term(node));
            }
        }
        return ids.at(callee.result);
    }
    bool scalar(Id id) const {
        return !id || nodes[id].type->shape.empty();
    }
    const Shape& shape(Id id) const {
        return nodes[id].type->shape;
    }
    size_t rank() const {
        size_t maximum = 0;
        for (auto id : inputs)
            maximum = std::max(maximum, shape(id).size());
        return maximum;
    }
    bool projected() const {
        auto n = rank();
        return std::any_of(inputs.begin(), inputs.end(),
                           [&](Id id) { return !scalar(id) && shape(id).size() < n; });
    }
    bool supports(Role role, size_t i) const {
        if (projected()) {
            if (inputs.size() > 3)
                return false;
            if (role == Role::arithmetic)
                return true;
            if (role != Role::axis_sum)
                return false;
            const auto& op = fn.code[i];
            const auto& axes = shape(op.args[1].id());
            return axis_index(axes, op.args[2].text) + 1 == axes.size();
        }
        if (inputs.size() <= 2)
            return true;
        // A third input uses the spare stack argument. Axis operations
        // already carry a label there. A checked body has a different ABI.
        return inputs.size() == 3 && nodes[inputs.front()].type->element != Element::i32 &&
               (role == Role::arithmetic || role == Role::sum || role == Role::tree);
    }
    void parameters() {
        kernel.monad = inputs.size() == 1;
        // A projected kernel receives one contiguous span per call.
        // Missing the innermost axis makes a source constant on a span.
        if (projected()) {
            std::stable_sort(inputs.begin(), inputs.end(),
                             [&](Id a, Id b) { return shape(a).size() < shape(b).size(); });
        }
        const auto& frame = shape(inputs.back());
        const auto uniform = [&](Id id) {
            return scalar(id) || (!frame.empty() && shape(id).back().name != frame.back().name);
        };
        if (!kernel.monad) {
            // Canonicalize pointer placement only. The graph below maps
            // each source ID back to its original arithmetic position.
            std::stable_partition(inputs.begin(), inputs.end(), uniform);
            kernel.broadcast = uniform(inputs.front());
            terms[inputs.front()] = term({Op::left});
        }
        if (inputs.size() == 3) {
            kernel.third = uniform(inputs[1]) ? Third::scalar : Third::array;
            terms[inputs[1]] = term({Op::third});
        }
        if (scalar(inputs.back()))
            throw std::logic_error("array region is missing its frame");
        kernel.type = nodes[inputs.back()].type->element;
        terms[inputs.back()] = term({Op::right});
    }
    // Carry a representative input for each intermediate array. A
    // disjoint pair must agree at the first combination, even if a later
    // operation consumes the result without materializing the array.
    std::map<Id, Id> frames;
    struct Agreement {
        size_t step;
        Id a, b;
        Arg site;
    };
    std::vector<Agreement> checks;
    // The dense boundary compares varying inputs in their first-use
    // order. If a repeated operand changes the first pair, keep the
    // source comparison. Three projected inputs can also be reordered
    // by rank or stride. Two different ranks already have a canonical
    // diagnostic order, with the smaller rank first.
    bool boundary_order(const Agreement& check) const {
        if (projected())
            return inputs.size() == 2;
        return check.a == inputs[scalar(inputs.front()) ? 1 : 0];
    }
    void agreement(size_t i, Id a, Id b) {
        auto source = [&](Id id) -> Id {
            if (scalar(id))
                return 0;
            auto it = frames.find(id);
            return it == frames.end() ? id : it->second;
        };
        auto left = source(a), right = source(b);
        const auto& op = fn.code[i];
        if (left && right && left != right && (checks.empty() || inputs.size() == 3)) {
            checks.push_back({i, left, right, op.args[3]});
            origin = op.args[3];
        }
        frames[op.result] = !left || (right && shape(left).size() < shape(right).size()) ? right : left;
    }
    void lower(size_t root, const Program& p) {
        if (inputs.empty() || inputs.size() > 3)
            throw std::logic_error("invalid array region");
        parameters();
        origin = fn.code[root].args[3];
        for (auto i : steps) {
            const auto& op = fn.code[i];
            const auto& n = nodes[op.result];
            const auto a = op.args[0].id(), b = op.args[1].id();
            const auto y = value(b);
            if (n.role == Role::axis_sum || n.role == Role::axis_scan) {
                kernel.algorithm = n.role == Role::axis_sum ? Algorithm::axis_sum : Algorithm::axis_scan;
                kernel.result = y;
            } else if (n.role == Role::minimum || n.role == Role::maximum) {
                kernel.algorithm = n.role == Role::minimum ? Algorithm::minimum : Algorithm::maximum;
                kernel.result = y;
                // Empty extremes can fault at the fold, independently of
                // the producer's agreement check at its original site.
                origin = op.args[3];
            } else if (n.role == Role::sum || n.role == Role::tree) {
                kernel.algorithm = n.role == Role::tree ? Algorithm::tree : Algorithm::sum;
                kernel.result = y;
            } else {
                agreement(i, a, b);
                if (n.callee != SIZE_MAX)
                    kernel.result = expand(p.kernels.at(n.callee), a, y);
                else
                    kernel.result = a ? term({n.op, value(a), y}) : term({n.op, y});
                terms[op.result] = kernel.result;
            }
        }
        kernel.sites.resize(kernel.nodes.size());
    }
};

// A short inner axis can force a separate kernel call per row. Supply
// the same producer with contiguous inputs for use after packing. Keep
// the normal kernel for long spans and arbitrary gapped projections.
void tile_kernel(Instruction& op, const Region& r, Program& p) {
    const auto& original = r.kernel;
    const auto length = r.shape(r.inputs.back()).back().length;
    const auto bytes = original.type == Element::f32 ? 4u : 8u;
    const bool rows = original.algorithm == Algorithm::sum;
    auto& arg = op.args[r.inputs.size() == 3 ? 5 : 4];
    if (length != unknown && !projection::candidate(length, bytes, rows)) {
        arg = Arg::imm(0);
        return;
    }
    if (!rows && !original.broadcast) {
        arg = Arg::addr(original.symbol);
        return;
    }
    auto& tile = p.kernels.emplace_back(original);
    tile.algorithm = Algorithm::map;
    tile.broadcast = false;
    if (tile.third != Third::none)
        tile.third = Third::array;
    tile.symbol = "$tile_" + std::to_string(p.kernels.size());
    arg = Arg::addr(tile.symbol);
    p.notes.push_back(r.fn.title + "  contiguous alternative for short named axes → " + tile.symbol);
}

void rewrite(Function& f, Program& p, const Methods& methods, KernelSupport kernels) {
    auto info = analyze(f, methods);
    std::vector<bool> erased(f.code.size());
    std::map<size_t, Instruction> checks;
    for (size_t i = f.code.size(); i-- > 0;) {
        auto& op = f.code[i];
        if (erased[i] || op.action != Action::call)
            continue;
        const auto& n = info[op.result];
        if (n.role == Role::literal || n.role == Role::other)
            continue;
        if (!kernels.complete() && n.role != Role::arithmetic)
            continue;
        Region r(f, info, n.group);
        std::string name;
        if (n.role == Role::matrix) {
            r.kernel.algorithm = Algorithm::matrix;
            r.kernel.type = info.at(op.args[1].id()).type->element;
            name = "matrix";
        } else {
            // A direct scalar/array call must be normalized even if the
            // surrounding expression cannot be fused into a single map.
            const bool scalar_call = n.callee != SIZE_MAX && op.args[0].id() &&
                                     (r.scalar(op.args[0].id()) || r.scalar(op.args[1].id()));
            r.collect(i, kernels.complete() || !scalar_call);
            if (!r.supports(n.role, i) || (!kernels.complete() && r.inputs.size() > 2)) {
                r.steps.clear();
                r.inputs.clear();
                r.collect(i, false);
            }
            if (r.steps.size() == 1 && n.callee != SIZE_MAX) {
                const auto a = op.args[0].id(), b = op.args[1].id();
                if (!a || (!info[a].type->shape.empty() && !info[b].type->shape.empty()))
                    continue;
            }
            r.lower(i, p);
            if (!kernels.accepts(r.kernel))
                continue;
            if (r.projected()) {
                const bool rows = n.role == Role::axis_sum;
                name = rows ? "rows" : "map";
                if (rows && r.kernel.row_expression() && r.inputs.size() == 2 &&
                    r.shape(r.inputs.front()).size() == 1) {
                    // One vector carrying exactly the final axis is shared
                    // by every row. Keep its pointer fixed between row tiles.
                    r.kernel.algorithm = Algorithm::weighted_rows;
                    name = "axis_weighted";
                    op.args[4] = std::move(op.args[2]);
                } else if (rows)
                    r.kernel.algorithm = Algorithm::sum;
                p.notes.push_back(f.title +
                                  (rows ? "  fused named-axis row reduction" : "  fused named-axis map"));
            } else if (n.role == Role::axis_sum || n.role == Role::axis_scan) {
                name = n.role == Role::axis_sum ? "axis_sum" : "axis_scan";
                if (n.role == Role::axis_sum && r.kernel.row_expression()) {
                    const auto& frame = info.at(op.args[1].id()).type->shape;
                    if (axis_index(frame, op.args[2].text) + 1 == frame.size()) {
                        r.kernel.algorithm = Algorithm::row_sum;
                        name = "axis_rows";
                    }
                }
                op.args[4] = std::move(op.args[2]);
            } else
                name = n.role == Role::arithmetic ? "map"
                       : r.kernel.extreme()       ? "extreme"
                       : n.role == Role::tree     ? "tree"
                                                  : "sum";
            for (auto j : r.steps)
                if (j != i)
                    erased[j] = true;
            if (r.kernel.third != Third::none) {
                op.args[4] = Arg::value(r.inputs[1]);
                name = "three_" + name;
            }
            if (r.projected() && r.kernel.algorithm != Algorithm::weighted_rows)
                name = "project_" + name;
            // The final boundary checks the last combination. Keep every
            // earlier dynamic merge at its source instruction. Even the
            // last merge needs a guard if fusing it would cross unrelated
            // work that can fail first. A contiguous suffix can run as one.
            size_t suffix_begin = i;
            while (suffix_begin && r.steps.contains(suffix_begin - 1))
                --suffix_begin;
            for (size_t j = 0; j < r.checks.size(); ++j) {
                const auto& c = r.checks[j];
                if (j + 1 == r.checks.size() && c.step >= suffix_begin && !r.kernel.extreme() &&
                    r.boundary_order(c))
                    break;
                const auto& dims = info[c.a].type->shape;
                if (dims == info[c.b].type->shape &&
                    std::none_of(dims.begin(), dims.end(), [](auto& d) { return d.length == unknown; }))
                    continue;
                const auto guard = c.step == i ? ++f.values : f.code[c.step].result;
                checks.emplace(c.step, Instruction{Action::call,
                                                   guard,
                                                   "hp_frame_guard",
                                                   {Arg::value(c.a), Arg::value(c.b), Arg{}, c.site}});
            }
            op.args[0] = r.kernel.monad ? Arg{} : Arg::value(r.inputs.front());
            op.args[1] = Arg::value(r.inputs.back());
            op.args[3] = r.origin;
        }
        auto& k = r.kernel;
        k.symbol = "$region_" + std::to_string(p.kernels.size());
        op.args[2] = Arg::addr(k.symbol);
        op.target = "hp_dense_" + name + "_" + k.input_suffix() + suffix(k.type);
        if (name.starts_with("project_"))
            tile_kernel(op, r, p);
        p.notes.push_back(f.title + "  " + std::to_string(std::max<size_t>(1, r.steps.size())) +
                          (r.steps.size() > 1 ? " array operations → " : " array operation → ") + k.symbol);
        p.kernels.push_back(std::move(k));
    }
    std::set<Id> live;
    for (size_t i = 0; i < f.code.size(); ++i)
        if (!erased[i])
            for (const auto& a : f.code[i].args)
                if (a.kind == Arg::Kind::value)
                    live.insert(a.id());
    std::vector<Instruction> code;
    for (size_t i = 0; i < f.code.size(); ++i) {
        auto& op = f.code[i];
        if (auto c = checks.find(i); c != checks.end())
            code.push_back(std::move(c->second));
        if (erased[i] || (info[op.result].role == Role::literal && !live.contains(op.result)))
            continue;
        code.push_back(std::move(op));
    }
    f.code = std::move(code);
}
} // namespace
void regions(ir::Program& program, ir::KernelSupport kernels) {
    Methods methods;
    for (size_t i = 0; i < program.kernels.size(); ++i)
        if (program.kernels[i].algorithm == Algorithm::map)
            methods.emplace(program.kernels[i].symbol, i);
    for (auto& f : program.functions)
        if (!f.specialized && !f.dense.empty())
            rewrite(f, program, methods, kernels);
}
} // namespace hap::transform
