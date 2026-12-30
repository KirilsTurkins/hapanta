#pragma once

#include <string>
#include <vector>

namespace hap::rt {
// Native tools can link request providers without linking wmain or
// requiring a compiled program's entry point and HAC requirements.
inline std::vector<std::string> arguments;
inline int exit_status = 0;
} // namespace hap::rt
