#include "common/byte_pair.hpp"
#include "standard/data/exports.hpp"
#include "standard/security/security.hpp"

namespace hap::rt::lib {
bool fixed_equal(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    // Keep every input read observable even after the first differing byte.
    const volatile char* x = left.data();
    const volatile char* y = right.data();
    unsigned difference = 0;
    for (size_t i = 0; i < left.size(); ++i)
        difference |= static_cast<unsigned char>(x[i] ^ y[i]);
    return difference == 0;
}

extern "C" constinit const standard::BytePair hp_pair_crypto_FixedEqual(fixed_equal);

HAP_STD(crypto,FixedEqual) {
    const auto left = octet_view(a), right = octet_view(b);
    return flag(fixed_equal(left, right));
}
} // namespace hap::rt::lib
