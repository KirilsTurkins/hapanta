#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincrypt.h>
#include "base64.hpp"
#include "../domain/failure.hpp"
#include <algorithm>
#include <stdexcept>

namespace desk::base64 {
std::string encode(std::string_view raw) {
    std::string out(4 * ((raw.size() + 2) / 3) + 1, '\0');
    DWORD n = static_cast<DWORD>(out.size());
    if (!CryptBinaryToStringA(reinterpret_cast<const BYTE*>(raw.data()), static_cast<DWORD>(raw.size()),
                              CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, out.data(), &n))
        throw std::runtime_error("base64 failed");
    out.resize(n);
    while (out.ends_with('='))
        out.pop_back();
    std::ranges::replace(out, '+', '-');
    std::ranges::replace(out, '/', '_');
    return out;
}

std::string decode(std::string_view segment) {
    if (segment.empty() || segment.size() > 256)
        throw Failure::denied;
    std::string text(segment);
    std::ranges::replace(text, '-', '+');
    std::ranges::replace(text, '_', '/');
    while (text.size() % 4)
        text.push_back('=');
    std::string bytes(text.size(), '\0');
    DWORD n = static_cast<DWORD>(bytes.size());
    if (!CryptStringToBinaryA(text.data(), n, CRYPT_STRING_BASE64, reinterpret_cast<BYTE*>(bytes.data()), &n,
                              nullptr, nullptr))
        throw Failure::denied;
    bytes.resize(n);
    if (encode(bytes) != segment)
        throw Failure::denied;
    return bytes;
}
} // namespace desk::base64
