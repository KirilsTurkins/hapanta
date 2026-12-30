#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include "credentials.hpp"
#include <format>
#include <iterator>
#include <stdexcept>

namespace desk {
std::string mac(std::string_view key, std::string_view data) {
    auto input = [](std::string_view s) { return reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())); };
    std::string digest(32, '\0');
    if (BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE, input(key), static_cast<ULONG>(key.size()), input(data),
                   static_cast<ULONG>(data.size()), reinterpret_cast<PUCHAR>(digest.data()), 32) < 0)
        throw std::runtime_error("CNG HMAC failed");
    return digest;
}

bool fixedEqual(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    const volatile char* x = a.data();
    const volatile char* y = b.data();
    unsigned diff = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(x[i] ^ y[i]);
    return diff == 0;
}

bool matches(std::string_view secret, std::string_view key, std::string_view expected) {
    std::string proof;
    proof.reserve(64);
    for (unsigned char b : mac(secret, key))
        std::format_to(std::back_inserter(proof), "{:02x}", b);
    return fixedEqual(proof, expected);
}
} // namespace desk
