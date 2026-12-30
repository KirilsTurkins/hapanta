#include "driver/link.hpp"
#include "workspace/snapshot.hpp"

namespace hap::driver {
namespace fs = std::filesystem;
bool same_file(const fs::path& a, const fs::path& b) {
    if (b.empty())
        return false;
    const auto left = workspace::source_path(a), right = workspace::source_path(b);
    const workspace::PathOrder less;
    if (!less(left, right) && !less(right, left))
        return true;
    std::error_code ec;
    return fs::equivalent(left, right, ec);
}

void preflight(const fs::path& output, const wchar_t* extension, bool force,
               std::span<const fs::path> inputs) {
    if (output.empty())
        return;
    if (extension && output.extension() != extension)
        throw std::runtime_error("wrong output extension for " + utf8(output));
    const auto type = fs::symlink_status(output).type();
    if (type != fs::file_type::not_found && (!force || type != fs::file_type::regular))
        throw std::runtime_error(utf8(output) + " exists, use --force to replace a regular output file");
    for (const auto& input : inputs)
        if (same_file(output, input))
            throw std::invalid_argument("output conflicts with an input file: " + utf8(input));
}

} // namespace hap::driver
