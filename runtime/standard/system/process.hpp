#pragma once
#include "standard/data/scope.hpp"
#include <filesystem>

namespace hap::rt::lib {
struct ProcessResult {
    int64_t status;
    std::string output, error;
};
ProcessResult run_child(const std::filesystem::path&, const Strings&, size_t limit,
                        std::chrono::milliseconds timeout,
                        const std::filesystem::path& cwd = {});
} // namespace hap::rt::lib
