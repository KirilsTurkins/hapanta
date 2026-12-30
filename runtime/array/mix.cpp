#include "array/mix.hpp"
#include "core/fixed.hpp"
#include "core/record_shape.hpp"

#include <algorithm>

namespace hap::rt {
namespace {
V mismatch(size_t position) {
    return tag("mismatch", natural(position));
}

// A boxed row owns its complete value. Inspect it in place so validating
// a wide matrix never makes a second matrix of temporary scalar handles.
struct Rows {
    const Cells& boxes;
    bool reverse;
    const V& operator[](size_t i) const {
        const auto& item = boxes.at(reverse ? boxes.size() - 1 - i : i);
        return item.get<Cells>().at(0);
    }
};

template <class T> V dense(const Rows& rows, Kind kind, Shape shape) {
    std::vector<T> output;
    output.reserve(volume(shape));
    for (size_t i = 0; i < rows.boxes.size(); ++i) {
        const auto& row = rows[i];
        if (row.kind == Kind::any)
            continue; // a contextual empty
        const auto& values = row.get<std::vector<T>>();
        if (values.size() == 1)
            output.push_back(values[0]);
        else
            output.insert(output.end(), values.begin(), values.end());
    }
    return stored(kind, std::move(output), std::move(shape));
}

V materialize_rows(const Rows& rows, const V& element, Shape shape) {
    const auto kind = element.kind;
    if (fixed(kind))
        return with_fixed(kind, [&]<class T> { return dense<T>(rows, kind, std::move(shape)); });
    if (exact(kind))
        return dense<Exact>(rows, kind, std::move(shape));
    if (kind == Kind::f32)
        return dense<float>(rows, kind, std::move(shape));
    if (kind == Kind::f64)
        return dense<double>(rows, kind, std::move(shape));
    if (kind == Kind::text)
        return dense<std::string>(rows, kind, std::move(shape));
    if (kind == Kind::character)
        return dense<uint32_t>(rows, kind, std::move(shape));
    if (kind == Kind::flag)
        return dense<uint8_t>(rows, kind, std::move(shape));
    Cells cells;
    cells.reserve(volume(shape));
    for (size_t i = 0; i < rows.boxes.size(); ++i) {
        const auto& row = rows[i];
        if (row.scalar())
            cells.push_back(row);
        else
            for (size_t j = 0; j < row.size(); ++j)
                cells.push_back(cell(row, j));
    }
    return stored(kind, std::move(cells), std::move(shape), element);
}

// A zero-length leading axis supplies no row from which to infer widths.
// A repeated variable may already have been fixed by the frame itself.
V empty_result(const V& target, Axis leading, const Constraints& bindings) {
    Shape shape = target.shape;
    shape.front() = std::move(leading);
    for (auto& axis : shape) {
        if (axis.length == unknown && bindings && bindings->contains(axis.variable))
            axis.length = bindings->at(axis.variable);
        if (axis.length == unknown)
            return mismatch(0);
        axis.variable.clear();
    }
    return tag("mixed", allocate(element_form(target), shape));
}
} // namespace

V mix_as(const V& target, const V& input, bool reverse) {
    if (!target.form || target.scalar() || input.shape.size() != 1 ||
        (input.kind != Kind::box && !(input.kind == Kind::any && !input.size())))
        throw std::invalid_argument("typed ↑ expects an array form and a vector of boxes");
    if (input.form)
        return form(Kind::alternative);
    const auto n = input.size();
    const auto& outer = target.shape.front();
    if (named(input.shape) && input.shape.front().name != outer.name)
        return mismatch(0);
    if (outer.length != unknown && outer.length != n)
        return mismatch(std::min(n, outer.length));
    Axis leading{outer.name, n, {}};
    Constraints bindings;
    constrain(leading, outer, bindings);
    if (!n)
        return empty_result(target, std::move(leading), bindings);
    const Rows rows{input.get<Cells>(), reverse};
    auto expected = target;
    expected.shape.erase(expected.shape.begin());
    const auto& tail = rows[0].shape;
    auto element = element_form(target);
    bool dynamic_record = false;
    size_t i = 0;
    try {
        for (; i < n; ++i) {
            const auto& row = rows[i];
            if (row.form || row.shape != tail || tail.size() != expected.shape.size())
                return mismatch(i);
            if (row.kind == Kind::any && row.size() == 0) {
                if (!conforms(allocate(element_form(expected), tail), expected, bindings))
                    return mismatch(i);
                continue;
            }
            if (!conforms(row, expected, bindings))
                return mismatch(i);
            // The input can bind a wildcard, but it cannot silently
            // promote, reinterpret or mix different numeric widths.
            if (element.kind == Kind::any)
                element = element_form(row);
            if (element.kind != Kind::alternative && element.kind != row.kind)
                return mismatch(i);
            if (element.kind == Kind::opaque && element.payload != element_form(row).payload)
                return mismatch(i);
            if (element.kind == Kind::record && !dynamic_record) {
                const auto type = element_form(row);
                if (!i)
                    element = type;
                else if (!identical(element, type) && !join_record_shape(element, type)) {
                    // A declared alternative field can hold different
                    // records even though their shapes cannot be merged.
                    if (target.kind != Kind::record)
                        return mismatch(i);
                    element = element_form(target);
                    dynamic_record = true;
                }
            }
        }
        auto shape = append(Shape{leading}, tail);
        return tag("mixed", materialize_rows(rows, element, std::move(shape)));
    } catch (const std::invalid_argument&) {
        return mismatch(std::min(i, n - 1));
    } catch (const std::overflow_error&) {
        return mismatch(std::min(i, n - 1));
    }
}

HAP_ENTRY P hp_mix_as(P target, P rows, P, Site site) {
    return result(site, [&] { return mix_as(*target, *rows); });
}
} // namespace hap::rt
