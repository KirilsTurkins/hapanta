#pragma once

#include "digest_linux.hpp"
#include "probe.hpp"

namespace hap::receipt {
// A deployment check, never a proof of authorization. Only an
// application-specific MAC is embedded. The system ID stays local.
// In a minimal container without a provisioned ID, tie the result
// to this boot instead of accepting an empty or universal value.
inline Token issue() {
    std::string id;
    std::ifstream("/etc/machine-id") >> id;
    bool ephemeral = id.empty() || id == "uninitialized";
    if (ephemeral) {
        id.clear();
        std::ifstream("/proc/sys/kernel/random/boot_id") >> id;
        std::erase(id, '-');
    }
    if (id.size() != 32 || id.find_first_not_of("0123456789abcdef") != id.npos ||
        id.find_first_not_of('0') == id.npos)
        throw std::runtime_error("local Linux installation identity is unavailable");
    const auto set = host::domain();
    std::array<uint8_t, sizeof(marker) + 1 + std::tuple_size_v<host::CpuSet>> input{};
    std::memcpy(input.data(), marker, sizeof(marker));
    input[sizeof(marker)] = ephemeral;
    std::copy(set.begin(), set.end(), input.begin() + sizeof(marker) + 1);
    const auto digest = linux_host::sha256(input, {reinterpret_cast<const uint8_t*>(id.data()), id.size()});
    return Token(digest.begin(), digest.end());
}
inline bool local(std::span<const uint8_t> token) {
    if (token.size() != 32)
        return false;
    const auto expected = issue();
    return std::equal(token.begin(), token.end(), expected.begin());
}
} // namespace hap::receipt
