#pragma once

#include "syntax/tree.hpp"

#include <map>

namespace hap {
// A resolved module in a workspace snapshot. Source units stay on the
// developer side of the compiler.
struct SourceUnit {
    Block body;
    std::string module;
    std::map<std::string, std::string, std::less<>> aliases;
    std::string file;
    std::string version; // Exact external release, if any.
};
} // namespace hap
