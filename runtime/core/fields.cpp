#include "array/repeat.hpp"
#include "core/columns.hpp"
#include "core/fixed.hpp"

namespace hap::rt {
namespace {
const V& member(const V& x, const std::string& name) {
    if (x.kind == Kind::record && x.scalar()) {
        const auto& fields = x.get<Fields>();
        const auto found = fields.find(name);
        if (found != fields.end())
            return found->second;
    }
    throw std::invalid_argument("missing field " + name);
}

// A dense scalar field is a column over the record frame. Construct it
// directly. Records sharing one immutable payload also share the result
// of their field lookup. The generic assembler handles nonuniform cells.
template <class T> V column(const V& x, const V& type, const std::string& name) {
    const auto& rows = x.get<Cells>();
    std::vector<T> output;
    output.reserve(rows.size());
    for (size_t i = 0; i < rows.size();) {
        const auto& value = member(rows[i], name);
        if (value.form || !value.scalar() || value.kind != type.kind)
            return {};
        const auto& item = value.get<std::vector<T>>().front();
        const auto* payload = rows[i].payload.get();
        size_t end = i + 1;
        while (end < rows.size() && rows[end].payload.get() == payload)
            ++end;
        if (end == i + 1)
            output.push_back(item);
        else
            output.insert(output.end(), end - i, item);
        i = end;
    }
    return stored(type.kind, std::move(output), x.shape);
}

V dense_column(const V& x, const V& type, const std::string& name) {
    if (columnar(x))
        return read_column(x, name);
    switch (type.kind) {
    case Kind::f32:
        return column<float>(x, type, name);
    case Kind::f64:
        return column<double>(x, type, name);
    case Kind::i32:
        return column<int32_t>(x, type, name);
    case Kind::flag:
        return column<uint8_t>(x, type, name);
    case Kind::text:
        return column<std::string>(x, type, name);
    case Kind::character:
        return column<uint32_t>(x, type, name);
    default:
        if (fixed(type.kind))
            return with_fixed(type.kind, [&]<class T> { return column<T>(x, type, name); });
        if (exact(type.kind))
            return column<Exact>(x, type, name);
        return {};
    }
}
} // namespace

bool has(const V& v, std::string_view name) {
    return v.scalar() && v.kind == Kind::record && v.get<Fields>().contains(name);
}

V field(const V& x, const std::string& name) {
    if (x.scalar())
        return member(x, name);
    if (columnar(x))
        return read_column(x, name);
    // A concrete array of tagged results can have the same field on
    // every row even when its declared alternatives do not. Infer the
    // column from the first row and check the remaining rows in order.
    auto type = x.kind == Kind::alternative && !x.form && x.size()
                    ? describe_value(member(x.get<Cells>().front(), name))
                    : field(element_form(x), name);
    if (x.form) {
        type.shape = append(x.shape, type.shape);
        return type;
    }
    if ((x.kind == Kind::record || x.kind == Kind::alternative) && type.form && type.scalar()) {
        auto result = dense_column(x, type, name);
        if (result.payload)
            return result;
    }
    Cells cells;
    cells.reserve(x.size());
    for (size_t i = 0; i < x.size(); ++i)
        cells.push_back(field(cell(x, i), name));
    return assemble(cells, x.shape, type);
}
// One box per complete field. Reading a column directly avoids
// reconstructing each row, and a row layout can share its original
// field payloads. Replay the mapper for missing fields and empty frames.
HAP_ENTRY P hp_box_field(P fn, P rows, const char* name, Site site) {
    return result(site, [&] {
        auto original = [&] { return each(*fn, nullptr, rows, site); };
        if (rows->kind != Kind::record || rows->form || rows->scalar() || !rows->size())
            return original();
        const auto proto = element_form(*rows);
        if (!has(proto, name))
            return original();
        Cells values;
        values.reserve(rows->size());
        if (columnar(*rows)) {
            const auto column = read_column(*rows, name);
            for (size_t i = 0; i < column.size(); ++i)
                values.push_back(box(cell(column, i)));
        } else {
            const std::string field_name(name);
            for (const auto& row : rows->get<Cells>()) {
                const auto& value = member(row, field_name);
                if (value.form)
                    return original();
                values.push_back(box(value));
            }
        }
        auto type = element_form(values.front());
        return stored(Kind::box, std::move(values), rows->shape, std::move(type));
    });
}

HAP_ENTRY P hp_repeat_field(P data, P, const char* name, Site site) {
    return result(site, [&] {
        const auto& plan = repeated(data);
        if (plan.compressed()) {
            const auto type = field(element_form(plan.source), name);
            if (type.form && type.scalar()) {
                auto selected = dense_column(plan.source, type, name);
                if (selected.payload)
                    return repeat(plan.counts, selected);
            }
        }
        return field(plan.expand(), name);
    });
}
} // namespace hap::rt
