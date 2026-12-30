#pragma once

#include <filesystem>

namespace hap::workspace::dist {
// Different commands have independent publication locks. The file may
// survive a crash, but ownership always ends with the OS handle.
class Guard {
#ifdef _WIN32
    void* handle;
#else
    int handle;
#endif

  public:
    enum class Operation { restore, build };
    Guard(const std::filesystem::path& root, Operation operation);
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
    ~Guard();
};
} // namespace hap::workspace::dist
