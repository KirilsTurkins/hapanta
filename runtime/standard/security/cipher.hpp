#pragma once
#include "standard/security/crypto.hpp"

namespace hap::rt::lib::crypto {
using Mutable = std::span<uint8_t>;
// Exactly one tag is present. Opening a message receives an expected tag.
// Sealing it receives space for the generated tag.
bool authenticated(bool aes, Input key, Input nonce, Input aad, Input data, Mutable output, Input expected,
                   Mutable generated);
void encrypt_blocks(Input key, Input blocks, Mutable output);
void cmac(Input key, Input data, Mutable output);
} // namespace hap::rt::lib::crypto
