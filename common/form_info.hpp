#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace hap {
// A structural check counts each field occurrence, even for shared
// subrecords. Use the same bounds when proving a check at compile time.
inline constexpr unsigned form_visit_limit = 128, form_depth_limit = 16;

enum class FormPart : uint64_t {
    kind,
    form,
    rank,
    shape,
    variables,
    element,
    cell,
    choices,
    shareable,
    count
};
inline constexpr std::array<std::string_view, static_cast<size_t>(FormPart::count)> form_fields{
    "kind", "form", "rank", "shape", "variables", "element", "cell", "choices", "shareable"};
} // namespace hap
