#pragma once
#include "standard/desktop/windows.hpp"
#include <cstring>

namespace hap::rt::lib {
// Windows reports a failed page-in by exception, even on a read-only mapping.
inline bool copy_view(void* target, const void* source, size_t n) {
    __try {
        std::memcpy(target, source, n);
        return true;
    } __except (GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER
                                                              : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}
} // namespace hap::rt::lib
