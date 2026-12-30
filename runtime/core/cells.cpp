#include "core/cells.hpp"
#include "core/slice.hpp"
#include "core/record_shape.hpp"
#include "core/loops.hpp"
#include "core/tree.hpp"

#include <algorithm>
#include <bit>
#include <numeric>

namespace hap::rt {
Partition::Partition(P x, const V& pattern) : input(x), whole(!pattern.form) {
    if (!input)
        return;
    if (whole) {
        cell = input->shape;
        return;
    }
    const auto& axes = input->shape;
    auto step = strides(axes);
    std::vector<bool> used(axes.size());
    const auto& dims = pattern.shape;
    if (dims.size() > axes.size())
        throw std::invalid_argument("insufficient rank for " + type_name(pattern));
    for (size_t i = 0; i < dims.size(); ++i) {
        const auto axis = named(dims) ? axis_index(axes, dims[i].name) : axes.size() - dims.size() + i;
        if (used[axis])
            throw std::invalid_argument("repeated cell axis");
        if (!named(dims) && named(axes))
            throw std::invalid_argument("expected positional cell axes");
        used[axis] = true;
        cell.push_back(axes[axis]);
        cell_strides.push_back(step[axis]);
    }
    for (size_t i = 0; i < axes.size(); ++i) {
        if (used[i])
            continue;
        frame.push_back(axes[i]);
        frame_strides.push_back(step[i]);
    }
}
V Partition::prototype() const {
    if (!input)
        return {};
    auto t = element_form(*input);
    t.shape = cell;
    return t;
}
V Partition::part(size_t i) const {
    if (whole || (frame.empty() && input->shape == cell))
        return *input;
    if (input->form)
        return prototype();
    if (cell.empty())
        return rt::cell(*input, i);
    auto dest = allocate(element_form(*input), cell);
    const auto base = offset(i, frame, frame_strides);
    for (size_t j = 0, count = dest.size(); j < count; ++j)
        assign(dest, j, *input, base + offset(j, cell, cell_strides));
    return dest;
}
void CellResults::append_cell(size_t i, const Shape& frame, const V& answer) {
    if (i == 0) {
        element = describe_value(answer);
        out = allocate(element_form(element), append(frame, element.shape));
    } else if (answer.kind != element.kind || answer.shape != element.shape) {
        throw std::invalid_argument("unequal result cells, use ⊂ for a ragged result");
    } else if (answer.kind == Kind::record || answer.kind == Kind::opaque) {
        const auto actual = describe_value(answer);
        if (!identical(actual, element)) {
            if (!join_record_shape(element, actual))
                throw std::invalid_argument("unequal result cells, use ⊂ for a ragged result");
            out.payload->set_element(element_form(element));
        }
    }
    for (size_t j = 0, m = answer.size(); j < m; ++j)
        assign(out, cursor++, answer, j);
}

void CellResults::append_literal(size_t i, const Shape& frame, const V& answer, size_t count) {
    // All cells in the run have the same proven scalar literal. The
    // normal first append checks shape and reports the original index.
    append_cell(i, frame, answer);
    if (count == 1)
        return;
    if (!answer.scalar() || !count || count - 1 > out.size() - cursor)
        throw std::logic_error("invalid literal run");
    std::visit(
        [&](auto& storage) {
            if constexpr (requires { storage.data(); })
                std::fill_n(storage.data() + cursor, count - 1, storage[cursor - 1]);
            else
                throw std::logic_error("invalid literal storage");
        },
        out.payload->edit());
    cursor += count - 1;
}

V lift(const Partition& left, const Partition& right, const Operation& f, Site site, P result_form) {
    const auto frame = agree(left.frame, right.frame);

    const auto n = volume(frame);
    const bool query =
        (left.input && left.input->form && !left.descriptor) || (right.input->form && !right.descriptor);
    // A scalar union law describes every cell, even when the first row
    // has a different tag from its neighbours. An empty frame needs no
    // speculative invocation of a value-dependent branch.
    const bool choices =
        result_form && result_form->form && result_form->scalar() && result_form->kind == Kind::alternative &&
        result_form->payload &&
        std::ranges::all_of(result_form->get<Cells>(), [](const V& v) { return v.scalar(); });
    if (choices && (query || !n)) {
        auto type = *result_form;
        if (!query)
            return allocate(type, frame);
        type.shape = frame;
        return type;
    }
    if (frame.empty()) {
        auto a = left.input ? left.part(0) : V{};
        auto b = right.part(0);
        return f(left.input ? &a : nullptr, &b, site);
    }
    if (!n || n == unknown || query) {
        // Only forms enter the empty frame. Preserve actual scalar data such
        // as a window width when it has no frame of its own.
        auto a = left.input && left.frame.empty() ? left.part(0) : left.prototype();
        auto b = right.frame.empty() ? right.part(0) : right.prototype();
        auto t = describe_value(f(left.input ? &a : nullptr, &b, site));
        t.shape = append(frame, t.shape);
        if (query)
            return t;
        if (n == unknown ||
            std::any_of(t.shape.begin(), t.shape.end(), [](auto& axis) { return axis.length == unknown; }))
            throw std::invalid_argument("indeterminate result shape for empty frame");
        return allocate(element_form(t), t.shape);
    }
    const auto ls = project(left.frame, frame), rs = project(right.frame, frame);
    CellResults results;
    if (choices)
        results.out = allocate(*result_form, frame);
    for (size_t i = 0; i < n; ++i) {
        Scope scope;
        if (arena.current_index == unknown)
            arena.current_index = i;
        auto a = left.input ? left.part(offset(i, frame, ls)) : V{};
        auto b = right.part(offset(i, frame, rs));
        auto answer = f(left.input ? &a : nullptr, &b, site);
        if (choices) {
            if (answer.form)
                throw std::invalid_argument("a lifted result must supply a concrete alternative");
            results.out.write<Cells>()[i] = std::move(answer);
        } else
            results.append_cell(i, frame, answer);
    }
    return std::move(results.out);
}
V map_cells(const V& l, const V& r, P a, P b, Operation fn, Site site) {
    return lift(Partition(a, l), Partition(b, r), fn, site);
}
V map_rank(const V& fn, P a, P b, size_t ra, size_t rb, Site site) {
    auto cell_pattern = [](P input, size_t rank) {
        if (!input)
            return V{};
        if (rank > input->shape.size())
            throw std::invalid_argument("rank exceeds argument rank");
        Shape dims(input->shape.end() - static_cast<ptrdiff_t>(rank), input->shape.end());
        return form(Kind::any, std::move(dims));
    };
    return map_cells(
        cell_pattern(a, ra), cell_pattern(b, rb), a, b, [&](P x, P y, Site s) { return invoke(fn, x, y, s); },
        site);
}
V each(const V& fn, P a, P b, Site site) {
    return map_rank(fn, a, b, 0, 0, site);
}

V run_kernel(const Rule& rule, P a, P b, const Shape& frame, Site site) {
    const auto kind = b->kind;
    auto n = volume(frame);
    Shape reduced;
    if (rule.family == Family::window)
        reduced = vector_shape(n == unknown ? n : (n < rule.width ? 0 : n - rule.width + 1));
    const auto& answer = rule.family == Family::map ? frame : reduced;
    if (b->form || (a && a->form))
        return form(kind, answer);
    auto out = allocate(form(kind), answer);
    if (out.size())
        execute_kernel(rule, a, b, out, n, site);
    return out;
}
namespace {
template <class T> void floating_kernel(const Rule& rule, P a, P b, V& out, size_t n) {
    auto x = a ? elements<T>(*a).data() : nullptr;
    auto y = elements<T>(*b).data();
    auto dest = out.write<std::vector<T>>().data();
    if (rule.family == Family::tree) {
        loops::pairwise(rule.kernel, x, y, dest, n, rule.broadcast);
        return;
    }
    if (rule.family == Family::sum) {
        rule.kernel(x, y, dest, n);
        return;
    }
    // A window can overlap the next worker's input. Outputs are always
    // disjoint. Give each callback its own trailing width - 1 elements.
    const size_t halo = rule.family == Family::window ? rule.width - 1 : 0;
    loops::map(std::bit_cast<PartitionMap>(rule.kernel), x, y, dest, n - halo, halo, rule.broadcast);
}
} // namespace
void execute_kernel(const Rule& rule, P a, P b, V& out, size_t n, Site site) {
    const auto kind = b->kind;
    if (kind == Kind::i32) {
        const auto kernel = std::bit_cast<Checked>(rule.kernel);
        auto error = loops::checked(kernel, a ? a->get<Ints>().data() : nullptr, b->get<Ints>().data(),
                                    out.write<Ints>().data(), n, rule.broadcast);
        if (error) {
            const auto code = static_cast<size_t>(error & 65535);
            fault(code <= rule.sites.size() && code ? rule.sites[code - 1].c_str() : site, "i32 overflow",
                  static_cast<size_t>(error >> 16));
        }
    } else if (kind == Kind::f32)
        floating_kernel<float>(rule, a, b, out, n);
    else if (kind == Kind::f64)
        floating_kernel<double>(rule, a, b, out, n);
    else
        throw std::logic_error("unexpected native map element type");
}
} // namespace hap::rt
