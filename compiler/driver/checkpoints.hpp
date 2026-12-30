#pragma once

#include <filesystem>

namespace hap::ir {
struct DebugInfo;
}

namespace hap::driver {
void write_checkpoints(const std::filesystem::path& output, const ir::DebugInfo& debug);
} // namespace hap::driver
