#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace hap::workspace {
class Query;
}

namespace hap::driver {
int approve_project(int argc, wchar_t** argv);
void require_local_project_path(const std::filesystem::path& path);

// Directory commands resolve to the regular file compiler and explicit
// grants. These arguments live until the native child has exited.
struct ProjectCommand {
    ProjectCommand(int argc, wchar_t** argv, workspace::Query* sources = nullptr);
    std::vector<wchar_t*> pointers;

  private:
    std::vector<std::wstring> args;
    void application(int argc, wchar_t** argv, workspace::Query* sources);
    void starter(int argc, wchar_t** argv);
    void manage(int argc, wchar_t** argv);
};
} // namespace hap::driver
