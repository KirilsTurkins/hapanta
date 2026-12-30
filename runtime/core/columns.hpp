#pragma once

#include "core/value.hpp"

namespace hap::rt {
inline bool column_type(Kind kind) {
    return fixed(kind) || exact(kind) || floating(kind) || kind == Kind::flag || kind == Kind::character ||
           kind == Kind::text;
}
inline bool columnar(const V& x) {
    return x.kind == Kind::record && !x.form && !x.scalar() && x.payload &&
           x.payload->get_if<Columns>();
}
V column_records(Fields data);
V read_column(const V& x, const std::string& name);
V read_row(const V& x, size_t i);

// The frame can be renamed or reshaped independently of its backing
// storage. Copying a column handle updates the shape without modifying
// any of the records or arrays that share the same bytes.
template <class F> V transform_columns(const V& x, F fn) {
    Fields fields;
    for (const auto& [key, source] : x.get<Columns>().values) {
        auto column = source;
        column.shape = x.shape;
        fields.emplace(key, fn(column, key));
    }
    return column_records(std::move(fields));
}
} // namespace hap::rt
