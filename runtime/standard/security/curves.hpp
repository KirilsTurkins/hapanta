#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace hap::rt::lib::asymmetric {
class P256Key {
    std::array<uint8_t, 32> secret{};

  public:
    P256Key() = default;
    P256Key(const P256Key&) = delete;
    P256Key& operator=(const P256Key&) = delete;
    ~P256Key();
    bool generate(std::span<uint8_t> share);
    bool load(std::span<const uint8_t> value, std::span<uint8_t> share);
    bool sign(std::span<const uint8_t> digest, std::span<uint8_t> signature) const;
    bool agree(std::span<const uint8_t> peer, std::span<uint8_t> shared) const;
};

// Callers bind the accepted curve and digest to their protocol profile.
bool ecdsa(std::span<const uint8_t> x, std::span<const uint8_t> y, std::span<const uint8_t> digest,
           std::span<const uint8_t> signature);
} // namespace hap::rt::lib::asymmetric
