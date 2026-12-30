#include "x64/generate.hpp"
#include "x64/pack.hpp"

namespace hap::x64 {
namespace {
// RCX and RDX are disjoint input and output buffers. R8 counts cells.
// R10 holds the original count so a failed scalar check can return the
// exact one-based byte offset, including all preceding vector blocks.
class Digits : public Pack {
    const ir::ByteMap& k;
    const unsigned outputs;
    Memory constant(const obj::Bytes& values) {
        return Memory::constant(image.constant(values, 32));
    }
    void advance(unsigned count) {
        emit({0x48, 0x83, 0xc1});
        byte(count * k.input_bytes);
        emit({0x48, 0x83, 0xc2});
        byte(count * outputs);
        emit({0x49, 0x83, 0xe8});
        byte(count);
    }
    void tail() {
        emit({0x4d, 0x85, 0xc0});
        auto empty = branch(0x84);
        const auto top = bytes.size();
        emit({0x45, 0x31, 0xc9}); // xor r9d,r9d
        std::vector<size_t> bad;
        for (unsigned i = 0; i < k.input_bytes; ++i) {
            emit({0x0f, 0xb6, 0x41});
            byte(i);
            if (k.digit_bits < 8) {
                byte(0x3d);
                word(1u << k.digit_bits);
                bad.push_back(branch(0x83));
            }
            if (i) {
                emit({0x49, 0xc1, 0xe1});
                byte(k.digit_bits);
            }
            emit({0x49, 0x09, 0xc1}); // or r9,rax
        }
        // The entire cell is valid before the first store. Emit exactly
        // the needed number of bytes, in most-significant digit order.
        if (outputs > 1) {
            emit({0x49, 0x0f, 0xc9}); // bswap r9
            if (outputs < 8) {
                emit({0x49, 0xc1, 0xe9});
                byte(64 - 8 * outputs);
            }
        }
        for (unsigned i = 0; i < outputs;) {
            const unsigned left = outputs - i;
            const unsigned width = left >= 8 ? 8u : left >= 4 ? 4u : left >= 2 ? 2u : 1u;
            if (width == 2)
                byte(0x66);
            byte(width == 8 ? 0x4c : 0x44);
            byte(width == 1 ? 0x88 : 0x89);
            byte(0x4a);
            byte(i);
            i += width;
            if (i < outputs) {
                emit({0x49, 0xc1, 0xe9});
                byte(8 * width);
            }
        }
        advance(1);
        resolve(branch(0x85), top);
        here(empty);
        emit({0x31, 0xc0, 0xc3}); // success
        for (unsigned i = 0; i < bad.size(); ++i) {
            here(bad[i]);
            emit({0x4c, 0x89, 0xd0, 0x4c, 0x29, 0xc0}); // rax = r10 - r8
            emit({0x48, 0x6b, 0xc0});
            byte(k.input_bytes);
            emit({0x48, 0x83, 0xc0});
            byte(i + 1);
            byte(0xc3);
        }
    }
    void shuffle(const obj::Bytes& bytes_) {
        auto mask = constant(bytes_);
        prefix(1, 0, &mask, 2);
        byte(0x00);
        modrm(0, mask);
    }
    void combine() {
        // Pair adjacent unsigned digits as high*base+low in 16 bits.
        // For four-digit groups a second pair sum produces a dword.
        // All partial results are exact for the admitted field widths.
        obj::Bytes pairs, quads;
        for (unsigned i = 0; i < 16; ++i)
            obj::put16(pairs, uint16_t(256 + (1u << k.digit_bits)));
        auto weights = constant(pairs);
        prefix(1, 0, &weights, 2);
        byte(0x04);
        modrm(0, weights); // vpmaddubsw
        if (k.digit_bits != 4) {
            for (unsigned i = 0; i < 8; ++i)
                obj::put32(quads, 65536 + (1u << (2 * k.digit_bits)));
            memop(0xf5, 1, 0, 0, constant(quads)); // vpmaddwd
        }
        const unsigned width = k.digit_bits == 4 ? 2u : 4u;
        const unsigned keep = k.digit_bits == 6 ? 3u : 1u;
        obj::Bytes order(32, 0x80);
        for (unsigned lane : {0u, 16u}) {
            unsigned next = lane;
            for (unsigned i = 0; i < 16; i += width)
                for (unsigned j = keep; j-- > 0;)
                    order[next++] = uint8_t(i + j);
        }
        shuffle(order);
        // Keep the live dwords at the start of each lane.
        obj::Bytes indices;
        auto words = k.digit_bits / 2;
        for (unsigned i = 0; i < 8; ++i)
            obj::put32(indices, i < words ? i : i < 2 * words ? 4 + i - words : 0);
        memop(0x6f, 2, 1, 0, constant(indices));
        prefix(1, 1, nullptr, 2);
        emit({0x36, 0xc0}); // vpermd ymm0,ymm1,ymm0
    }
    bool blocks() {
        const auto bits = k.digit_bits;
        if (32 % k.input_bytes || (bits != 1 && (bits & 1)))
            return false;
        const unsigned cells = 32 / k.input_bytes;
        emit({0x49, 0x83, 0xf8});
        byte(cells);
        auto small = branch(0x82);
        auto top = bytes.size();
        vex = wide = true;
        memop(0x6f, 2, 0, 0, Memory{1, -1, 0, 0, {}});
        size_t retry = 0;
        if (bits < 8) {
            auto forbidden = constant(obj::Bytes(32, static_cast<uint8_t>(256 - (1u << bits))));
            prefix(1, 0, &forbidden, 2);
            byte(0x17);
            modrm(0, forbidden); // vptest
            retry = branch(0x85);
        }
        Memory out{2, -1, 0, 0, {}};
        if (bits == 1) {
            obj::Bytes order;
            for (unsigned i = 0; i < 32; ++i)
                order.push_back(uint8_t((i % 16) ^ 7));
            shuffle(order);
            prefix(1, 0);
            emit({0x71, 0xf0, 7}); // vpsllw
            prefix(1, 0);
            emit({0xd7, 0xc0, 0x89, 0x02}); // vpmovmskb and store eax
        } else if (bits == 8)
            memop(0x7f, 2, 0, 0, out);
        else {
            combine();
            if (bits == 6) {
                prefix(1, 0, nullptr, 3, false, 0, 1);
                emit({0x39, 0xc1, 1}); // vextracti128 xmm1,ymm0,1
            }
            wide = false;
            if (bits == 2)
                memop(0xd6, 1, 0, 0, out); // vmovq
            else
                memop(0x7f, 2, 0, 0, out);
            if (bits == 6)
                memop(0xd6, 1, 1, 0, Memory{2, -1, 0, 16, {}});
        }
        advance(cells);
        emit({0x49, 0x83, 0xf8});
        byte(cells);
        resolve(branch(0x83), top);
        if (bits < 8)
            here(retry); // retry the first failing block one cell at a time
        emit({0xc5, 0xf8, 0x77});
        here(small);
        return true;
    }

  public:
    Digits(obj::Image& os, const ir::ByteMap& spec)
        : Pack(os), k(spec), outputs(static_cast<unsigned>(spec.widths.size())) {}
    void generate(Target target, Report& report) {
        if (!k.valid() || k.mode != ByteMode::digits)
            throw std::logic_error("invalid digit map");
        start(k.symbol, k.visible);
        emit({0x4d, 0x89, 0xc2}); // mov r10,r8
        const bool vectorized = !target.scalar && target.avx && target.avx2 && blocks();
        if (vectorized)
            report.avx = report.avx2 = true;
        tail();
        finish();
        report.details.push_back(k.symbol + "  " + std::to_string(k.digit_bits) + "-bit digits  " +
                                 std::to_string(k.input_bytes) + " → " + std::to_string(outputs) +
                                 " byte cells  " +
                                 (vectorized ? "checked AVX2 + scalar tail" : "checked scalar"));
    }
};
} // namespace
void emit_byte_digits(obj::Image& image, const ir::ByteMap& k, Target target, Report& report) {
    Digits(image, k).generate(target, report);
}
} // namespace hap::x64
