#pragma once

// A deployment check only. No user identifiers,
// device identifiers, passwords, private material or network access.
#include <cstdint>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <span>
#include <vector>

namespace hap::receipt {
inline constexpr char marker[] = "Hapanta local installation 1";
inline constexpr size_t limit = 4096;
using Token = std::vector<uint8_t>;
} // namespace hap::receipt

#if defined(_WIN64)
#include "receipt_windows.hpp"
#elif defined(__APPLE__)
#include "receipt_macos.hpp"
#else
#include "receipt_linux.hpp"
#endif

namespace hap::receipt {
// HAP7 stores capabilities, cache sizes and two device target selections
// after the length, before the variable-length machine receipt.
inline constexpr size_t header_size = 44;
inline bool verify(const uint8_t* profile) {
    uint32_t length{};
    std::memcpy(&length, profile + 16, 4);
    if (!length || length > limit)
        return false;
    return local({profile + header_size, length});
}
inline Token read(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return {};
    const auto size = in.tellg();
    if (size <= 0 || size > static_cast<std::streamoff>(limit))
        return {};
    Token token(static_cast<size_t>(size));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(token.data()), static_cast<std::streamsize>(token.size())))
        return {};
    return token;
}
} // namespace hap::receipt
