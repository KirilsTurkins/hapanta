#pragma once

#include "pipeline/local.hpp"

#include <filesystem>

namespace hap::workspace {
class BuildSession;
}

namespace hap::pipeline {
// Paths and capabilities are explicit inputs. The pipeline has no dependency
// on command arguments, process launching, output files or JSON.
struct Input {
    std::filesystem::path source, standard;
    std::map<std::string, std::string> grants;
    // Raw file contents, keyed by their name in the launch record.
    std::map<std::string, std::string> resources;
    // Borrowed from the enclosing workspace command, only during compilation.
    workspace::BuildSession* session = nullptr;
};

hir::Program application(const Input&);
void check(const Input& input, bool optimize);
// Stop at the same verified IR used for code generation. A caller can
// examine the debug table or optimization decisions without emitting code.
ir::Program prepare(const Input& input, const Options& options, const machine::LocalMachine& machine);
NativeProgram compile(const Input& input, const Options& options, const machine::LocalMachine& machine);
} // namespace hap::pipeline
