#pragma once
#include "standard/data/library.hpp"

namespace hap::rt::lib {
// Tagged protocols may change their payload form between items. Keep
// each reply as its own cell. Uniform data still uses dense storage.
inline V replies(const Cells& cells, V empty = {}) {
    if (cells.empty()) {
        if (empty.kind != Kind::any)
            return list(cells, std::move(empty));
        return stored(Kind::alternative, Cells{}, vector_shape(0), form(Kind::alternative));
    }
    const auto type = describe_value(cells.front());
    bool uniform = type.scalar();
    for (auto& x : cells) {
        if (!uniform || !identical(type, describe_value(x))) {
            uniform = false;
            break;
        }
    }
    if (uniform)
        return list(cells);
    return stored(Kind::alternative, cells, vector_shape(cells.size()), form(Kind::alternative));
}
inline Strings string_vector(const V& x) {
    positional(x);
    if (!x.size())
        return {};
    require(x.kind == Kind::text, "expected a vector of texts");
    return x.get<Strings>();
}
inline V record_form(Fields fields) {
    return complete_record(record(std::move(fields)));
}
inline V merge_fields(const V& x, Fields fields) {
    if (x.kind != Kind::unit)
        fields.insert(x.get<Fields>().begin(), x.get<Fields>().end());
    return record(std::move(fields));
}
} // namespace hap::rt::lib
