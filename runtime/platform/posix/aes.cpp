#include "platform/posix/aes.hpp"
#include <hapanta/detail/sha2.hpp>
#include <limits>

namespace hap::rt::lib::crypto {
namespace {
using aes::Block;
using aes::Key;
using digest_impl::load_be;
using digest_impl::store_be;
// SP 800-38D, Algorithm 1. Bit zero of the polynomial is the most
// significant bit of the first octet. Both loops have fixed bounds.
struct Product {
    uint64_t high, low;
    explicit Product(const Block& v)
        : high(load_be<uint64_t>(v.data())), low(load_be<uint64_t>(v.data() + 8)) {}
    void absorb(const Block& h) {
        uint64_t a = 0, b = 0;
        for (auto byte : h) {
            for (unsigned bit = 0; bit < 8; ++bit) {
                uint64_t mask = uint64_t{0} - ((byte >> (7 - bit)) & 1);
                a ^= high & mask;
                b ^= low & mask;
                auto reduction = (uint64_t{0} - (low & 1)) & UINT64_C(0xe100000000000000);
                low = (low >> 1) | (high << 63);
                high = (high >> 1) ^ reduction;
            }
        }
        high = a;
        low = b;
    }
    void write(Block& out) const {
        store_be(out.data(), high);
        store_be(out.data() + 8, low);
    }
};
class Ghash {
    Block h{}, state{};
    void absorb(Input input) {
        for (size_t i = 0; i < input.size(); ++i)
            state[i] ^= input[i];
        Product v(state);
        v.absorb(h);
        v.write(state);
    }

  public:
    explicit Ghash(const Key& key) {
        key.encrypt(h);
    }
    ~Ghash() {
        erase(this, sizeof(*this));
    }
    void update(Input input) {
        while (!input.empty()) {
            size_t n = std::min<size_t>(16, input.size());
            absorb(input.first(n));
            input = input.subspan(n);
        }
    }
    Block finish(uint64_t a, uint64_t n, Block mask) {
        Block sizes;
        store_be(sizes.data(), a * 8);
        store_be(sizes.data() + 8, n * 8);
        absorb(sizes);
        aes::add(mask, state.data());
        return mask;
    }
};
void transform(const Key& key, Block counter, Input data, Mutable out) {
    uint32_t sequence = 1;
    Block pad{};
    Wipe wipe{pad.data(), pad.size()};
    while (!data.empty()) {
        store_be(counter.data() + 12, ++sequence);
        pad = counter;
        key.encrypt(pad);
        auto n = std::min(data.size(), pad.size());
        for (size_t i = 0; i < n; ++i)
            out[i] = data[i] ^ pad[i];
        out = out.subspan(n);
        data = data.subspan(n);
    }
}
void double_block(Block& x) {
    auto carry = 0u;
    for (size_t i = 16; i-- > 0;) {
        unsigned next = x[i] >> 7;
        x[i] = static_cast<uint8_t>((x[i] << 1) | carry);
        carry = next;
    }
    x[15] ^= static_cast<uint8_t>(0x87u & (0u - carry));
}
} // namespace
void encrypt_blocks(Input material, Input blocks, Mutable out) {
    Key key(material);
    Block v{};
    for (size_t i = 0; i < blocks.size(); i += 16) {
        std::memcpy(v.data(), blocks.data() + i, 16);
        key.encrypt(v);
        std::memcpy(out.data() + i, v.data(), 16);
    }
    erase(v.data(), v.size());
}
void cmac(Input material, Input message, Mutable out) {
    Key key(material);
    Block chain{}, sub{};
    Wipe clear_sub{sub.data(), sub.size()};
    key.encrypt(sub);
    double_block(sub);
    while (message.size() > 16) {
        aes::add(chain, message.data());
        key.encrypt(chain);
        message = message.subspan(16);
    }
    if (message.size() < 16) {
        double_block(sub);
        chain[message.size()] ^= 0x80;
    }
    for (size_t i = 0; i < message.size(); ++i)
        chain[i] ^= message[i];
    aes::add(chain, sub.data());
    key.encrypt(chain);
    std::copy(chain.begin(), chain.end(), out.begin());
    erase(chain.data(), chain.size());
}
bool authenticated(bool aes_mode, Input material, Input nonce, Input aad, Input input, Mutable out,
                   Input expected, Mutable generated) {
    require(
        nonce.size() == 12 && out.size() == input.size() && input.size() <= UINT32_MAX &&
            aad.size() <= UINT32_MAX &&
            ((expected.empty() && generated.size() == 16) || (expected.size() == 16 && generated.empty())),
        "invalid AEAD buffers");
    if (!aes_mode) {
        require(material.size() == 32, "invalid ChaCha key width");
        return chacha(material, nonce, aad, input, out, expected, generated);
    }
    Key key(material);
    Block initial{};
    std::copy(nonce.begin(), nonce.end(), initial.begin());
    initial[15] = 1;
    auto mask = initial;
    Wipe wipe{mask.data(), mask.size()};
    key.encrypt(mask);
    Ghash hash(key);
    hash.update(aad);
    if (expected.empty()) {
        transform(key, initial, input, out);
        hash.update(out);
        auto tag = hash.finish(aad.size(), input.size(), mask);
        std::copy(tag.begin(), tag.end(), generated.begin());
    } else {
        hash.update(input);
        auto tag = hash.finish(aad.size(), input.size(), mask);
        if (!valid_tag(expected, tag))
            return false;
        transform(key, initial, input, out);
    }
    return true;
}
} // namespace hap::rt::lib::crypto
