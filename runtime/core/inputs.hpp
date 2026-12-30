#pragma once
#include "core/value.hpp"

namespace hap::rt {
// Read one projection from verified object data. Missing fields and
// abstract inputs decline the specialization before any output escapes.
inline P projected(P left, P right, Site& data) {
    auto root = *data++;
    const std::string_view field(data);
    data += field.size() + 1;
    auto input = root == 2 ? left : root == 3 ? right : nullptr;
    if (!input || input->form)
        return nullptr;
    if (field.empty())
        return input;
    if (!input->scalar() || input->kind != Kind::record)
        return nullptr;
    const auto& fields = input->get<Fields>();
    const auto it = fields.find(field);
    return it == fields.end() || it->second.form ? nullptr : &it->second;
}
} // namespace hap::rt
