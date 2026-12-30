#pragma once
#include "digest_macos.hpp"
#include "probe.hpp"
#include <uuid/uuid.h>

namespace hap::receipt {
// Store only an application-specific digest. The local host identity
// never appears in a release, a generated object or diagnostic output.
inline Token issue() {
    uuid_t machine{};
    const timespec limit_time{2, 0};
    if (gethostuuid(machine, &limit_time) || uuid_is_null(machine))
        throw std::runtime_error("unavailable macOS host identity");
    const auto domain = host::allowed();
    const auto family = host::hardware_property("hw.cpufamily");
    std::array<uint8_t, sizeof(marker) + sizeof(domain) + sizeof(family) + 1> input{};
    std::memcpy(input.data(), marker, sizeof(marker));
    std::memcpy(input.data() + sizeof(marker), &domain, sizeof(domain));
    std::memcpy(input.data() + sizeof(marker) + sizeof(domain), &family, sizeof(family));
#ifdef __aarch64__
    input.back() = 2;
#else
    input.back() = 1;
#endif
    const auto token = macos_host::sha256(input, machine);
    return Token(token.begin(), token.end());
}
inline bool local(std::span<const uint8_t> token) {
    if (token.size() != 32)
        return false;
    const auto expected = issue();
    return std::equal(token.begin(), token.end(), expected.begin());
}
} // namespace hap::receipt
