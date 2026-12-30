#pragma once

#include <array>
#include <cstdint>
#include <string_view>

// The target, authority and exact Win64 signature travel together. Source
// cannot supply an export name, an address or a destination pointer.
namespace hap::host {
enum class Access { wall, counter, frequency, file };
enum class Abi { store_u64, query_i64, read_buffer, write_buffer, flush_handle, close_handle };
struct Import {
    std::string_view verb, external, symbol, owner;
    Access access;
    Abi abi;
    constexpr bool dyad() const {
        return abi != Abi::close_handle && abi != Abi::flush_handle;
    }
};

#define HAP_IMPORT(owner, name, access, abi)                                                                 \
    Import {                                                                                                 \
        "native.windows." #name, "__imp_" #name, "$win64_" #name, "$std/" #owner, Access::access, Abi::abi   \
    }
// Native source navigation matches comma-delimited import names verbatim.
// clang-format off
inline constexpr std::array imports{
    HAP_IMPORT(time,GetSystemTimePreciseAsFileTime,wall,store_u64),
    HAP_IMPORT(time,QueryPerformanceCounter,counter,query_i64),
    HAP_IMPORT(time,QueryPerformanceFrequency,frequency,query_i64),
    HAP_IMPORT(fs,ReadFile,file,read_buffer),
    HAP_IMPORT(fs,WriteFile,file,write_buffer),
    HAP_IMPORT(fs,FlushFileBuffers,file,flush_handle),
    HAP_IMPORT(fs,CloseHandle,file,close_handle)
};
// clang-format on
#undef HAP_IMPORT

inline const Import* find(std::string_view name) {
    for (auto& item : imports)
        if (item.verb == name)
            return &item;
    return nullptr;
}
inline const Import* get(uint64_t index) {
    return index < imports.size() ? &imports[static_cast<size_t>(index)] : nullptr;
}
inline uint64_t index(const Import& item) {
    return static_cast<uint64_t>(&item - imports.data());
}
inline bool reserved(std::string_view symbol) {
    return symbol.starts_with("$win64_") || symbol.starts_with("__imp_");
}
} // namespace hap::host
