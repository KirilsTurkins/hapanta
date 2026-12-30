#pragma once
#include "core/slice.hpp"
#include "standard/data/providers.hpp"
#include <span>
#ifdef _WIN32
#include "standard/desktop/windows.hpp"
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#else
#include <hapanta/detail/sha2.hpp>
#endif

namespace hap::rt::lib::crypto {
using Input = std::span<const uint8_t>;

inline Input input(const V& value) {
    positional(value);
    require(!value.form && value.kind == Kind::u8, "expected u8 data");
    return elements<uint8_t>(value);
}
Input input(V&&) = delete;

inline V output(Bytes data) {
    const auto size = data.size();
    return stored(Kind::u8, std::move(data), vector_shape(size));
}

inline void erase(void* data, size_t size) noexcept {
#ifdef _WIN32
    SecureZeroMemory(data, size);
#else
    digest_impl::erase(data, size);
#endif
}
// Keep intermediate key material out of freed buffers, including on exceptions.
struct Wipe {
    void* data;
    size_t size;
    ~Wipe() {
        erase(data, size);
    }
};

#ifdef _WIN32
inline ULONG length(Input data) {
    require(data.size() <= ULONG_MAX, "cryptographic input exceeds the host limit");
    return static_cast<ULONG>(data.size());
}

// CNG declares these read-only buffers as PUCHAR.
inline PUCHAR pointer(Input data) {
    return const_cast<PUCHAR>(data.data());
}
#endif
} // namespace hap::rt::lib::crypto
