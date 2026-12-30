#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dpapi.h>

namespace hap::receipt {
struct Blob {
    DATA_BLOB value{};
    Blob() = default;
    Blob(const Blob&) = delete;
    ~Blob() {
        LocalFree(value.pbData);
    }
};
inline bool local(std::span<const uint8_t> token) {
    if (token.empty() || token.size() > limit)
        return false;
    DATA_BLOB in{static_cast<DWORD>(token.size()), const_cast<BYTE*>(token.data())};
    Blob opened;
    return CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN,
                              &opened.value) &&
           opened.value.cbData == sizeof(marker) && !std::memcmp(opened.value.pbData, marker, sizeof(marker));
}
} // namespace hap::receipt
