#pragma once

#include "workspace/dependencies.hpp"

namespace hap::json {
class Fields;
}
namespace hap::driver::library_json {
void workflows(json::Fields&, const workspace::dist::Tasks&, const workspace::dist::Profiles&,
               std::string_view key);
void graph(const workspace::dist::Workspace&, const workspace::dist::Installation* restored);
void archive(const std::filesystem::path&, const workspace::dist::Archive&, artifact::View, bool inspect);
void diagnostic(json::Fields&, const Diagnostic&);
void failure(const std::exception&);
void failure(const Diagnostic&);
} // namespace hap::driver::library_json
