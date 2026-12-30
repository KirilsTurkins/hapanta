#pragma once
#include "standard/data/library.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <utility>

namespace hap::rt::lib {
inline std::wstring wide(std::string_view s) {
    if (s.empty())
        return {};
    require(s.size() <= INT_MAX, "input text too long");
    auto len = static_cast<int>(s.size());
    auto n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), len, nullptr, 0);
    require(n > 0, "invalid UTF-8");
    std::wstring out(static_cast<size_t>(n), 0);
    require(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), len, out.data(), n) == n,
            "invalid UTF-8");
    return out;
}
inline std::string narrow(std::wstring_view s) {
    if (s.empty())
        return {};
    require(s.size() <= INT_MAX, "input text too long");
    auto len = static_cast<int>(s.size());
    auto n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), len, nullptr, 0, nullptr, nullptr);
    require(n > 0, "invalid UTF-16");
    std::string out(static_cast<size_t>(n), 0);
    require(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), len, out.data(), n, nullptr,
                                nullptr) == n,
            "invalid UTF-16");
    return out;
}
struct NativeHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    NativeHandle() = default;
    explicit NativeHandle(HANDLE h) : value(h) {}
    NativeHandle(const NativeHandle&) = delete;
    NativeHandle& operator=(const NativeHandle&) = delete;
    NativeHandle(NativeHandle&& other) noexcept : value(std::exchange(other.value, INVALID_HANDLE_VALUE)) {}
    NativeHandle& operator=(NativeHandle&& other) noexcept {
        if (this != &other) {
            close();
            value = std::exchange(other.value, INVALID_HANDLE_VALUE);
        }
        return *this;
    }
    explicit operator bool() const {
        return value && value != INVALID_HANDLE_VALUE;
    }
    bool close() {
        return !*this || CloseHandle(std::exchange(value, INVALID_HANDLE_VALUE)) != 0;
    }
    ~NativeHandle() {
        close();
    }
};
} // namespace hap::rt::lib
