#pragma once

#include "common/device/image.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstring>

namespace hap::device {
// Resolve optional execution APIs using only the Windows system
// directory. No SDK, package-relative DLLs or user-supplied paths.
class DriverLibrary {
    HMODULE library;

  public:
    explicit DriverLibrary(const wchar_t* name) noexcept
        : library(LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {}
    DriverLibrary(const DriverLibrary&) = delete;
    DriverLibrary& operator=(const DriverLibrary&) = delete;
    ~DriverLibrary() {
        if (library)
            FreeLibrary(library);
    }
    template <class... Args> using Entry = int(WINAPI*)(Args...);
    template <class... Args> Entry<Args...> entry(const char* name) const noexcept {
        auto proc = library ? GetProcAddress(library, name) : nullptr;
        Entry<Args...> result{};
        static_assert(sizeof(proc) == sizeof(result));
        std::memcpy(&result, &proc, sizeof(result));
        return result;
    }
};
} // namespace hap::device
