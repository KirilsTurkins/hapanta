#pragma once

#include <filesystem>
#include <iosfwd>

namespace hap::analysis {
struct Document;
}

namespace hap::driver {
int inspect_source(const std::filesystem::path& file);
int inspect_resources(const std::filesystem::path& directory);
int inspect_batch(const std::filesystem::path& snapshot);
void write_analysis(std::ostream&, const analysis::Document&);
void write_language(std::ostream&);
} // namespace hap::driver
