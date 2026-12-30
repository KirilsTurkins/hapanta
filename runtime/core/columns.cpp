#include "core/columns.hpp"
#include "core/algorithm.hpp"

#include <algorithm>
#include <array>
#include <type_traits>

namespace hap::rt {
V column_records(Fields data) {
    if (data.empty())
        throw std::logic_error("empty column layout");
    Shape shape = data.begin()->second.shape;
    Fields type;
    for (auto& [name, x] : data) {
        if (x.form || (!column_type(x.kind) && !columnar(x)) || x.shape != shape || x.scalar())
            throw std::logic_error("inconsistent record column");
        type.emplace(name, element_form(x));
    }
    return stored(Kind::record, Columns{std::move(data)}, std::move(shape),
                  complete_record(record(std::move(type))));
}

V read_column(const V& x, const std::string& name) {
    const auto& data = x.get<Columns>().values;
    auto col = data.find(name);
    if (col == data.end())
        throw std::invalid_argument("missing field " + name);
    auto result = col->second;
    result.shape = x.shape;
    return result;
}
V read_row(const V& x, size_t i) {
    Fields row;
    for (const auto& [key, value] : x.get<Columns>().values)
        row.emplace(key, cell(value, i));
    return record(std::move(row));
}

namespace {
V broadcast_column(const V& x, const Shape& shape) {
    if (x.shape == shape)
        return x;
    const auto n = volume(shape);
    return std::visit(
        [&](const auto& source) -> V {
            using Buffer = std::decay_t<decltype(source)>;
            if constexpr (requires { source.data(); }) {
                if (x.scalar())
                    return stored(x.kind, Buffer(n, source.front()), shape);
                const auto strides = project(x.shape, shape);
                Buffer out;
                out.reserve(n);
                for (size_t i = 0; i < n; ++i)
                    out.push_back(source[offset(i, shape, strides)]);
                return stored(x.kind, std::move(out), shape);
            } else
                throw std::logic_error("invalid broadcast column");
        },
        x.payload->contents());
}
} // namespace

struct ColumnKernel {
    ColumnFormula formula;
    Map code;
    Kind type;
};

namespace {
V column_value(P src, const std::string& member) {
    if (!src)
        return {};
    V data;
    if (member.empty())
        data = *src;
    else {
        if (src->kind != Kind::record)
            return {};
        if (src->scalar() ? !has(*src, member) : !src->get<Columns>().values.contains(member))
            return {};
        data = field(*src, member);
    }
    if (!column_type(data.kind) || data.form || data.shape != src->shape)
        return {};
    return data;
}

V map_columns(const ColumnKernel& projection, P a, P b, const Shape& shape, Site site) {
    std::array<V, 2> args;
    unsigned count = 0;
    for (auto& input : projection.formula.inputs) {
        auto data = column_value(input.argument == 2 ? a : b, input.member);
        if (data.kind != projection.type)
            return {};
        args[count++] = broadcast_column(data, shape);
    }
    Rule map;
    map.kernel = projection.code;
    try {
        return run_kernel(map, count == 2 ? &args[1] : nullptr, &args[0], shape, site);
    } catch (const Fault&) {
        // A checked map cannot expose a partial result. Replay the pure
        // scalar equation to preserve its site and the enclosing frame.
        if (projection.type != Kind::i32)
            throw;
        return {};
    }
}
} // namespace

HAP_ENTRY P hp_column_map(P fn, Map kernel, const char* data, Site site, size_t n) {
    return result(site, [&] {
        auto formula = ColumnFormula::read({data, n});
        if (!formula || !kernel)
            throw std::logic_error("invalid record arithmetic map");
        auto kind = formula->type == "i32" ? Kind::i32 : formula->type == "f32" ? Kind::f32 : Kind::f64;
        auto f = std::make_shared<Callable>(*fn->get<Closure>());
        auto& rule = f->rules.at(0);
        rule.column_kernel = std::make_shared<ColumnKernel>(ColumnKernel{std::move(*formula), kernel, kind});
        return stored(Kind::verb, std::move(f));
    });
}

// Invoked after normal overload resolution. Only fully typed scalar
// parameters with dense, concrete fields can bypass cell dispatch.
V apply_columns(const Rule& rule, P a, P b, Site site) {
    auto valid = [](const V& pattern, P x) {
        return pattern.form && pattern.scalar() && !x->form &&
               (column_type(x->kind) || columnar(*x) || (x->scalar() && x->kind == Kind::record));
    };
    if (!rule.rcell || !valid(rule.right, b) || (a && (!rule.lcell || !valid(rule.left, a))) ||
        (b->scalar() && (!a || a->scalar())))
        return {};
    auto shape = a ? agree(a->shape, b->shape) : b->shape;
    if (rule.column_kernel)
        return map_columns(*rule.column_kernel, a, b, shape, site);
    Fields fields;
    for (const auto& column : rule.columns) {
        auto value = column_value(column.argument == 2 ? a : b, column.member);
        if (!value.payload)
            return {};
        auto output = broadcast_column(value, shape);
        if (column.result.empty())
            return output;
        fields.emplace(column.result, std::move(output));
    }
    return column_records(std::move(fields));
}

HAP_ENTRY P hp_column_rule(P fn, const char* data, size_t n, Site site) {
    return result(site, [&] {
        auto columns = decode_columns({data, n});
        if (!columns)
            throw std::logic_error("invalid compiled record layout");
        auto f = std::make_shared<Callable>(*fn->get<Closure>());
        f->rules.at(0).columns = std::move(*columns);
        return stored(Kind::verb, std::move(f));
    });
}
} // namespace hap::rt
