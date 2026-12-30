#pragma once

#include <filesystem>
#include <fcntl.h>
#include <stdio.h>

namespace hap::artifact {
// Both host operations publish in the destination directory. The kernel
// arbitrates concurrent writers even if preflight saw an empty destination.
inline int commit_file(const std::filesystem::path& staged, const std::filesystem::path& target,
                       bool replace) {
    if (replace)
        return ::rename(staged.c_str(), target.c_str());
#ifdef __APPLE__
    return ::renamex_np(staged.c_str(), target.c_str(), RENAME_EXCL);
#else
    return ::renameat2(AT_FDCWD, staged.c_str(), AT_FDCWD, target.c_str(), RENAME_NOREPLACE);
#endif
}
} // namespace hap::artifact
