#pragma once

#include "standard/desktop/windows.hpp"

#include <filesystem>
#include <span>

namespace hap::rt::lib {
struct ChildProcess {
    NativeHandle process;
    NativeHandle job;
};

// Supply stdin, stdout and stderr, followed by any dedicated control pipes.
// The caller retains the job handle for the entire supervised lifetime.
ChildProcess launch_child(const std::filesystem::path& executable, const Strings& args,
                          const std::filesystem::path& directory, wchar_t* environment,
                          std::span<HANDLE> handles, DWORD_PTR affinity = 0);
} // namespace hap::rt::lib
