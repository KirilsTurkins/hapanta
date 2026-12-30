#pragma once
#include "x64/generate.hpp"

#include <map>
#include <set>
#include <string>

namespace hap::x64 {
// A closure can carry a second entry for a complete pure scalar
// observation. Its only inputs are the original arguments.
class Methods {
    std::map<std::string, std::string, std::less<>> entries;

  public:
    Methods(obj::Image&, const ir::Program&, const std::set<std::string>& moments, Report&);
    bool accepts(const ir::Instruction&) const;
    void bind(ir::Instruction&) const;
};
} // namespace hap::x64
