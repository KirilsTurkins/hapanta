#pragma once

#include <cstdio>
#include <windows.h>

namespace hap {
// The console code page is shared with the invoking shell. Keep UTF-8
// through diagnostics and restore the original after the last output.
struct ConsoleEncoding {
    UINT original = GetConsoleOutputCP();
    bool changed = original && original != CP_UTF8 && SetConsoleOutputCP(CP_UTF8);
    ~ConsoleEncoding() {
        if (changed && GetConsoleOutputCP() == CP_UTF8) {
            std::fflush(stdout);
            std::fflush(stderr);
            SetConsoleOutputCP(original);
        }
    }
};
} // namespace hap
