#include "transform/optimize.hpp"
#include "common/polynomial.hpp"

#include <algorithm>
#include <charconv>

namespace hap::transform {
namespace {
using namespace ir;
struct Expression {
    Id range = 0;
    unsigned degree = 0;
    Id frame = 0; // original range or the slice defining this logical length
};
struct Range {
    bool valid = true;
    unsigned degree = 1;
    unsigned consumers = 0;
};
enum class Use { none, origin, sum, item, gather, length, shape, reverse, segment };
struct Observation {
    Id range = 0;
    Use use = Use::none;
    Id frame = 0;
};
bool leading(const Instruction& op) {
    const auto& axis = op.args[2];
    return (axis.kind == Arg::Kind::string || axis.kind == Arg::Kind::null) &&
           (axis.text.empty() || axis.text == "0");
}

void series(Function& f, Program& program) {
    // Each supported expression represents the first few terms of a
    // polynomial over one original ⍳. Its actual extent is kept in SSA.
    // Reject the whole lineage on any unknown or escaping consumer.
    std::vector<Range> ranges(f.values + 1);
    std::vector<Expression> expr(f.values + 1);
    std::vector<Observation> uses(f.values + 1);
    std::vector<unsigned> powers(f.values + 1, series_limit + 1);
    std::vector<bool> scalar(f.values + 1);
    for (const auto& [id, shape] : f.integers)
        if (shape.empty())
            scalar[id] = true;
    for (auto id : f.rational_scalars)
        scalar[id] = true;
    for (const auto& op : f.code) {
        const auto id = op.result;
        if (op.target == "hp_number" && op.args[2].text == "ℤ") {
            unsigned n = 0;
            const auto& s = op.args[1].text;
            auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), n);
            if (ec == std::errc{} && p == s.data() + s.size() && n <= series_limit)
                powers[id] = n;
        }
        Id root = 0;
        bool clean = op.action == Action::call;
        for (size_t j = 0; j < op.args.size(); ++j) {
            const auto& arg = op.args[j];
            if (arg.kind != Arg::Kind::value)
                continue;
            const auto src = expr[arg.id()].range;
            if (!src)
                continue;
            if (!root)
                root = src;
            if (root != src || j >= 2) {
                clean = false;
                ranges[src].valid = false;
            }
        }
        if (!root) {
            if (op.target == "hp_iota" && op.args[1].kind == Arg::Kind::value && f.integers.contains(id)) {
                uses[id] = {id, Use::origin, id};
                expr[id] = {id, 1, id};
            }
            continue;
        }
        auto& range = ranges[root];
        if (!clean || !range.valid) {
            range.valid = false;
            continue;
        }
        auto input = [&](size_t j) -> Id {
            return op.args[j].kind == Arg::Kind::value ? op.args[j].id() : 0;
        };
        const auto x = input(0), y = input(1);
        const auto left = expr[x], right = expr[y];
        const auto& name = op.target;
        // A slice has its own extent. Equal sample counts do not prove
        // equal real lengths, so never merge independently sized frames.
        if (left.range && right.range && left.frame != right.frame) {
            range.valid = false;
            continue;
        }
        const auto frame = left.range ? left.frame : right.frame;
        const bool seed = !x || scalar[x];
        Use use = Use::none;
        unsigned degree = series_limit + 1;
        if (right.range && seed && leading(op) &&
            (name == "hp_fold_add" || name == "hp_tree_add" || (name == "hp_single_round" && !x)))
            use = Use::sum;
        else if (right.range && !x && name == "hp_length")
            use = Use::length;
        else if (right.range && !x && name == "hp_shape")
            use = Use::shape;
        else if (!left.range && right.range && name == "hp_select" && right.degree <= 1 &&
                 f.integers.contains(y))
            use = Use::gather;
        else if (left.range && !right.range && leading(op) && name == "hp_select") {
            auto key = f.integers.find(y);
            if (key != f.integers.end() &&
                (key->second.empty() || (key->second.size() == 1 && key->second.front().length <= 64)))
                use = Use::item;
        } else if (right.range && seed && name == "hp_scan_add" && leading(op))
            degree = right.degree + 1;
        else if (!x && right.range && (name == "hp_neg" || name == "hp_checked_array"))
            degree = right.degree;
        else if (!x && right.range && name == "hp_reverse") {
            uses[id] = {root, Use::reverse, frame};
            degree = right.degree;
        } else if (right.range && scalar[x] &&
                   (name == "hp_take" || name == "hp_drop" || name == "hp_take_reversed" ||
                    name == "hp_drop_reversed")) {
            uses[id] = {root, Use::segment, frame};
            expr[id] = {root, right.degree, id};
            continue;
        } else if (left.range && scalar[y] && name == "hp_div")
            degree = left.degree;
        else if (left.range && !right.range && name == "hp_power" && powers[y] <= series_limit)
            degree = left.degree * powers[y];
        else if ((left.range || scalar[x]) && (right.range || scalar[y])) {
            if (name == "hp_add" || name == "hp_sub")
                degree = std::max(left.degree, right.degree);
            else if (name == "hp_mul")
                degree = left.degree + right.degree;
        }
        if (use != Use::none) {
            uses[id] = {root, use, frame};
            if (use == Use::sum || use == Use::gather || (use == Use::item ? x : y) != root)
                ++range.consumers;
        } else if (degree <= series_limit) {
            expr[id] = {root, degree, frame};
            range.degree = std::max(range.degree, degree);
        } else
            range.valid = false;
    }
    if (std::none_of(ranges.begin(), ranges.end(), [](const auto& r) { return r.valid && r.consumers; }))
        return;
    std::vector<Id> extent(f.values + 1);
    std::vector<Instruction> code;
    code.reserve(f.code.size());
    for (auto& op : f.code) {
        const auto id = op.result;
        const auto obs = uses[id];
        const auto& range = ranges[obs.range];
        if (range.valid && range.consumers) {
            const auto length = Arg::value(extent[obs.frame]);
            switch (obs.use) {
            case Use::none:
                break;
            case Use::origin:
                extent[id] = op.args[1].id();
                op.target = "hp_sample_range";
                op.args[0] = Arg::imm(range.degree + 1);
                program.notes.push_back(f.title + "  finite differences, degree ≤ " +
                                        std::to_string(range.degree) + ", at most " +
                                        std::to_string(range.degree + 1) + " samples");
                break;
            case Use::sum:
                op.target = "hp_sample_sum";
                op.args[2] = length;
                break;
            case Use::item:
                op.target = "hp_sample_select";
                op.args[2] = length;
                break;
            case Use::gather:
                op.target = "hp_sample_gather";
                op.args[4] = length;
                program.notes.push_back(f.title + "  affine gather without an index array");
                break;
            case Use::shape:
                op.target = "hp_virtual_shape";
                op.args[1] = length;
                break;
            case Use::length:
                op.target = "hp_virtual_length";
                op.args[1] = length;
                break;
            case Use::segment:
                extent[id] = ++f.values;
                code.push_back(
                    {Action::call,
                     extent[id],
                     "hp_sample_extent",
                     {op.args[0], length, Arg::imm(op.target.starts_with("hp_take")), op.args[3]}});
                [[fallthrough]];
            case Use::reverse:
                op.target.insert(3, "sample_");
                op.args[2] = length;
                break;
            }
        }
        code.push_back(std::move(op));
    }
    f.code = std::move(code);
}
} // namespace
void series(ir::Program& program) {
    for (auto& f : program.functions)
        if (!f.integers.empty())
            series(f, program);
}
} // namespace hap::transform
