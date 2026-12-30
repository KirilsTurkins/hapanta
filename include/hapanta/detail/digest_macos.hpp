#pragma once
#include "descriptor.hpp"
#include <CommonCrypto/CommonDigest.h>
#include <CommonCrypto/CommonHMAC.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace hap::macos_host {
using posix::Descriptor;
inline std::array<uint8_t, CC_SHA256_DIGEST_LENGTH> sha256(std::span<const uint8_t> bytes,
                                                           std::span<const uint8_t> key = {}) {
    std::array<uint8_t, CC_SHA256_DIGEST_LENGTH> digest{};
    if (!key.empty()) {
        CCHmac(kCCHmacAlgSHA256, key.data(), key.size(), bytes.data(), bytes.size(), digest.data());
        return digest;
    }
    CC_SHA256_CTX context{};
    if (!CC_SHA256_Init(&context))
        throw std::runtime_error("initialize SHA-256");
    while (!bytes.empty()) {
        auto n = static_cast<CC_LONG>(std::min<size_t>(bytes.size(), 1u << 20));
        if (!CC_SHA256_Update(&context, bytes.data(), n))
            throw std::runtime_error("update SHA-256");
        bytes = bytes.subspan(n);
    }
    if (!CC_SHA256_Final(digest.data(), &context))
        throw std::runtime_error("finish SHA-256");
    return digest;
}
} // namespace hap::macos_host
