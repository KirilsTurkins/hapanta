#pragma once

#include "hir/module.hpp"
#include "common/literal.hpp"

namespace hap::hir {
namespace limit {
inline constexpr uint32_t modules = 4096;
inline constexpr uint32_t statements = 131072;
inline constexpr uint32_t terms = 1048576;
inline constexpr uint32_t links = 2097152;
inline constexpr uint32_t imports = 131072;
inline constexpr uint32_t identifier = 1024;
inline constexpr uint32_t literal = 16 * 1024 * 1024;
inline constexpr uint32_t operands = 65536;
inline constexpr uint32_t depth = 256;
inline constexpr uint32_t blocks = 64;
} // namespace limit

// Alphabet checks are independent of tokenization. A private name is a
// numbered key in a namespace disjoint from all legal surface names.
struct NameId {
    uint32_t index{};
    bool verb{};
    std::string key() const;
};
NameId name_id(std::string_view key);
bool identifier(std::string_view name, bool private_keys = false);
void unicode(std::string_view text);
Number checked_number(std::string_view spelling);
void validate(const Modules& modules);
} // namespace hap::hir
