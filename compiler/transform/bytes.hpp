#pragma once
#include "ir/program.hpp"
#include "hir/terms.hpp"

#include <map>
#include <optional>

namespace hap::transform {
using ByteCaptures = std::map<std::string, const ir::ByteMap*, std::less<>>;
std::optional<ir::ByteMap> byte_map(const ir::Function& body);
bool byte_cell(const Stmt&);
std::optional<ir::ByteMap> byte_expansion(const ir::Function& body);
void expand_chunks(ir::Program&);
std::optional<ir::ByteMap> byte_function(const ir::Function& body, const ByteCaptures& = {});
std::optional<ir::ByteMap> byte_update(const ir::Function& body);
std::optional<ir::ByteMap> typed_byte_map(const Stmt&, const ir::Function& body, const ByteCaptures& = {});
} // namespace hap::transform
