#pragma once
#include "x64/generate.hpp"
#include "common/request_entry.hpp"

#include <map>

namespace hap::x64 {
// Supplemental native entries use value words across pure calls. Never
// change a function's ordinary entry, visible ABI or source-level body.
class ValueMethods {
    std::map<std::string, std::string, std::less<>> entries;
    std::map<std::string, std::string, std::less<>> requests;
    std::map<std::string, ir::Arg, std::less<>> constants;

  public:
    ValueMethods(obj::Image&, const ir::Program&, Target, Report&);
    bool accepts(const ir::Instruction&) const;
    void bind(ir::Instruction&) const;
    void bind_literal_indices(obj::Image&, ir::Function&, Target, Report&) const;
};
} // namespace hap::x64
