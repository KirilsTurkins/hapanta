#include "core/record_shape.hpp"
#include "core/columns.hpp"

#include <algorithm>

namespace hap::rt {
namespace {
bool combine(V& previous, const V& next) {
    if (!previous.form || !next.form || previous.kind != next.kind ||
        previous.shape.size() != next.shape.size())
        return false;
    for (size_t i = 0; i < previous.shape.size(); ++i) {
        auto& a = previous.shape[i];
        const auto& b = next.shape[i];
        if (a.name != b.name || a.variable != b.variable)
            return false;
        if (a.length != b.length)
            a.length = unknown;
    }
    if (previous.payload == next.payload)
        return true;
    if (previous.kind != Kind::record)
        return identical(element_form(previous), element_form(next));
    auto fields = previous.get<Fields>();
    const auto& other = next.get<Fields>();
    if (fields.size() != other.size())
        return false;
    auto it = other.begin();
    for (auto& [name, type] : fields) {
        if (it->first != name || !combine(type, it->second))
            return false;
        ++it;
    }
    auto joined = complete_record(record(std::move(fields)));
    joined.shape = std::move(previous.shape);
    previous = std::move(joined);
    return true;
}

V zip_fields(const V& data) {
    const auto& fields = data.get<Fields>();
    const auto& shape = fields.begin()->second.shape;
    if (shape.empty())
        throw std::invalid_argument("record mix expects arrays in every field");
    Fields types;
    bool dense = true;
    for (auto& [name, items] : fields) {
        if (items.form != data.form || items.shape != shape)
            throw std::invalid_argument("record columns must have identical axes");
        types.emplace(name, element_form(items));
        dense &= column_type(items.kind) || columnar(items);
    }
    if (!data.form && dense)
        return column_records(fields);
    auto type = complete_record(record(std::move(types)));
    if (data.form) {
        type.shape = shape;
        return type;
    }
    auto rows = allocate(type, shape);
    auto& cells = rows.write<Cells>();
    for (size_t i = 0; i < cells.size(); ++i) {
        Fields row;
        for (auto& [name, items] : fields)
            row.emplace(name, cell(items, i));
        cells[i] = record(std::move(row));
    }
    return rows;
}
} // namespace

bool join_record_shape(V& previous, const V& incoming) {
    if (previous.kind != Kind::record || previous.shape != incoming.shape)
        return false;
    V merged = previous;
    if (!combine(merged, incoming))
        return false;
    previous = std::move(merged);
    return true;
}

// Interchange the outer record and array frames. Preserve dense
// columns recursively, including typed zero-length arrays.
V mix_records(const V& data) {
    if (data.scalar())
        return zip_fields(data);
    auto type = element_form(data);
    Fields columns;
    for (const auto& entry : type.get<Fields>())
        columns.emplace(entry.first, field(data, entry.first));
    return complete_record(record(std::move(columns)));
}
} // namespace hap::rt
