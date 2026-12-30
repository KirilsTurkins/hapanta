#pragma once

#include "link/platform.hpp"

namespace hap::linker::detail {
// This writer handles only the fixed first-party Windows x64 layout.
// Never accept PE headers, imports or section flags from a .hir file.
Bytes executable(const Platform& platform, uint32_t contract_rva, uint32_t& contract_offset);
uint32_t append(Platform& p, std::string name, uint32_t flags, Bytes data);
void unwind(Platform& p, Bytes procedures);
void rebase(Platform& p);
} // namespace hap::linker::detail
