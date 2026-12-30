#pragma once
#include "descriptor.hpp"
#include "sha2.hpp"

namespace hap::linux_host {
using posix::Descriptor;
// Shared by the native receipt, package verifier and runtime. A container
// may have disabled Linux AF_ALG or restricted the available algorithms.
inline std::array<uint8_t, 32> sha256(std::span<const uint8_t> bytes, std::span<const uint8_t> key = {}) {
    std::array<uint8_t, 32> out{};
    if (key.empty())
        digest_impl::digest<digest_impl::Sha2<256>>(bytes, out.data());
    else
        digest_impl::mac<digest_impl::Sha2<256>>(key, bytes, out.data());
    return out;
}
} // namespace hap::linux_host
