#pragma once
#include "core/value.hpp"

namespace hap::rt {
std::string field_path(const V& selector);
V selected_field(const V& data, std::string_view path);
V overlay(const V& left, const V& right);
V select_fields(const V& data, const V& names, bool keep);
} // namespace hap::rt
