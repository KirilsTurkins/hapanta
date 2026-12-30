#include "semantics/lower.hpp"
#include "common/polynomial.hpp"

#include <algorithm>
#include <charconv>

namespace hap::sem {
namespace {
using namespace ir;
struct Item {
    Id id = 0;
    Shape shape;
    unsigned dependencies = 0;
    bool exponent = false;
};

bool fits(const Shape& cell, const Shape& actual) {
    if (cell.size() != actual.size())
        return false;
    for (size_t j = 0; j < cell.size(); ++j) {
        const auto& d = cell[j];
        if (d.name != actual[j].name || !d.variable.empty() ||
            (d.length != unknown && d.length != actual[j].length))
            return false;
    }
    return true;
}
bool small_power(const std::string& value) {
    unsigned n = 0;
    const auto end = value.data() + value.size();
    const auto [p, ec] = std::from_chars(value.data(), end, n);
    return p == end && ec == std::errc{} && n <= series_limit;
}
} // namespace

// Substitute a small, lexically resolved ℤ equation. Validate the entire
// body in isolation before committing any instruction. A lifted scalar
// equation can change from cell order to operation order only for total
// arithmetic. Checked integers and potentially failing verbs stay calls.
Binding Builder::inline_integer(const Binding& function, const Binding& a, const Binding& b, const Span& at) {
    using namespace ir;
    if (b.type != "ℤ" || !b.shape || b.form || (a && (a.type != "ℤ" || !a.shape || a.form)))
        return {};
    const auto& body = c.program.functions.at(function.body_index);
    if (body.code.size() > 17 || body.values > 48 || !body.integers.contains(3) ||
        (a && !body.integers.contains(2)))
        return {};
    const bool scalar_rule = body.integers.at(3).empty() && (!a || body.integers.at(2).empty());
    if (!scalar_rule && (!fits(body.integers.at(3), *b.shape) || (a && !fits(body.integers.at(2), *a.shape))))
        return {};
    unsigned required = 0;
    std::vector<Item> values(body.values + 1);
    values[3] = {b.id, *b.shape, 2};
    if (a)
        values[2] = {a.id, *a.shape, 1};
    std::vector<Instruction> work;
    auto next = fn.values;
    if (scalar_rule) {
        if (a && !a.shape->empty())
            required |= 1;
        if (!b.shape->empty())
            required |= 2;
        if (required == 3 && a.id != b.id &&
            (*a.shape != *b.shape ||
             std::ranges::any_of(*a.shape, [](const auto& d) { return d.length == unknown; }))) {
            // The original call agrees both frames before evaluating a
            // cell. Keep its location even if the body reverses operands.
            work.push_back(
                {Action::call, ++next, "hp_frame_guard", {a.arg(), b.arg(), {}, Arg::str(at.location())}});
        }
    }

    bool generator = false;
    Item result;
    for (const auto& op : body.code) {
        if (op.action == Action::finish && &op == &body.code.back()) {
            if (op.args[0].kind != Arg::Kind::value)
                return {};
            result = values[op.args[0].id()];
            break;
        }
        if (op.action != Action::call)
            return {};
        const auto& name = op.target;
        // A nested equation may have been fully inlined already. An
        // actual use of a captured value still fails the check below.
        if (name == "hp_field" && op.args[0].id() == 1)
            continue;
        auto emitted = op;
        for (auto& arg : emitted.args)
            if (arg.kind == Arg::Kind::value) {
                const auto mapped = values[arg.id()].id;
                if (!mapped)
                    return {};
                arg = Arg::value(mapped);
            }
        auto& dest = values[op.result];
        dest.id = emitted.result = ++next;
        if (name == "hp_number" && op.args[2].text == "ℤ") {
            dest.exponent = small_power(op.args[1].text);
        } else {
            if (op.args[1].kind != Arg::Kind::value ||
                (op.args[0].kind != Arg::Kind::null && op.args[0].kind != Arg::Kind::value))
                return {};
            const auto& x = values[op.args[0].id()];
            const auto& y = values[op.args[1].id()];
            dest.dependencies = x.dependencies | y.dependencies;
            if (name == "hp_neg" || name == "hp_abs" || name == "hp_sign")
                dest.shape = y.shape;
            else if (name == "hp_add" || name == "hp_sub" || name == "hp_mul" || name == "hp_min" ||
                     name == "hp_max" || (name == "hp_power" && y.exponent)) {
                try {
                    dest.shape = agree(x.shape, y.shape);
                } catch (const std::invalid_argument&) {
                    return {};
                }
            } else if (!required && name == "hp_iota" && y.shape.empty()) {
                generator = true;
                dest.shape = Shape{{"", unknown, {}}};
            } else if (!required &&
                       (name == "hp_fold_add" || name == "hp_tree_add" || name == "hp_scan_add") &&
                       x.shape.empty()) {
                dest.shape = y.shape;
                try {
                    const auto axis = axis_index(y.shape, op.args[2].text);
                    if (name != "hp_scan_add")
                        dest.shape.erase(dest.shape.begin() + static_cast<ptrdiff_t>(axis));
                } catch (const std::invalid_argument&) {
                    return {};
                }
            } else
                return {};
        }
        work.push_back(std::move(emitted));
    }
    if (!result.id || (result.dependencies & required) != required)
        return {};
    // Keep an entire range-to-scalar computation in one shared body.
    // Inlining its result cannot expose its range to another consumer.
    if (generator && result.shape.empty())
        return {};
    for (auto& op : work)
        fn.code.push_back(std::move(op));
    for (size_t i = 4; i < values.size(); ++i)
        if (values[i].id)
            fn.integers.emplace(values[i].id, std::move(values[i].shape));
    fn.values = next;
    c.program.notes.push_back(fn.title + "  inlined exact equation " + body.title);
    Binding answer{result.id, "ℤ"};
    answer.shape = std::move(result.shape);
    return answer;
}
} // namespace hap::sem
