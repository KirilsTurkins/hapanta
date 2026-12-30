#pragma once

#include "values/space.hpp"
#include "values/equal.hpp"

namespace hap::rt::transient {
// A read-only view over either representation. Named axes, forms and
// non-vector shapes keep the ordinary value path.
struct Spellings {
    const TextItem* items = nullptr;
    const std::string* strings = nullptr;
    size_t size = 0;

    bool read(Word x) {
        if (auto node = object(x, Layout::strings)) {
            items = static_cast<const TextItem*>(node->data);
            size = node->size;
            return size <= 65536;
        }
        auto v = handle(x);
        if (!v || v->kind != Kind::text || v->form || v->shape.size() != 1 || named(v->shape) ||
            !v->shape.front().variable.empty() || !v->payload || v->size() > 65536)
            return false;
        auto words = v->payload->get_if<Strings>();
        if (!words || words->size() != v->size())
            return false;
        strings = words->data();
        size = words->size();
        return true;
    }
    std::string_view operator[](size_t i) const {
        return items ? std::string_view(items[i]) : std::string_view(strings[i]);
    }
    bool contains(std::string_view word) const {
        for (size_t i = 0; i < size; ++i)
            if (equal_bytes((*this)[i], word))
                return true;
        return false;
    }
};
} // namespace hap::rt::transient
