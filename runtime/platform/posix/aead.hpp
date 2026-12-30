#pragma once
#include "standard/security/cipher.hpp"
#include "standard/security/security.hpp"

namespace hap::rt::lib::crypto {
inline bool valid_tag(Input expected, Input computed) {
    auto view = [](Input piece) {
        return std::string_view(reinterpret_cast<const char*>(piece.data()), piece.size());
    };
    return fixed_equal(view(expected), view(computed));
}
bool chacha(Input key, Input nonce, Input aad, Input input, Mutable out, Input expected, Mutable generated);
} // namespace hap::rt::lib::crypto
