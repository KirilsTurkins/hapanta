#include "x64/generate.hpp"
#include "x64/pack.hpp"
#include "x64/byte_table.hpp"

#include <algorithm>

namespace hap::x64 {
namespace {
// Windows x64 leaf. RCX points to the first whole input cell, RDX to a
// disjoint result and R8 counts cells. The scalar tail never overreads.
class Fields : public Pack {
    const ir::ByteMap& k;
    const unsigned outputs;
    std::vector<size_t> failures;
    bool checked() const {
        return k.mode == ByteMode::guarded;
    }
    void advance(unsigned count) {
        emit({0x48, 0x83, 0xc1});
        byte(count * k.input_bytes);
        emit({0x48, 0x83, 0xc2});
        byte(count * outputs);
        emit({0x49, 0x83, 0xe8});
        byte(count);
    }
    void one() {
        emit({0x4c, 0x8d, 0x0d}); // lea r9,table[rip]
        ref(image.constant(obj::Bytes(k.table.begin(), k.table.end()), 16));
        const auto top = bytes.size();
        unsigned offset = 0;
        for (unsigned j = 0; j < outputs; ++j) {
            unsigned width = k.widths[j];
            unsigned end = offset % 8 + width;
            // Load at most the two bytes touched by this field. Reverse
            // the two-byte case to preserve Hapanta's big-endian ⊥.
            emit({0x0f, static_cast<uint8_t>(end > 8 ? 0xb7 : 0xb6), 0x41});
            byte(offset / 8);
            if (end > 8)
                emit({0x66, 0xc1, 0xc0, 0x08});
            if (end % 8) {
                emit({0xc1, 0xe8});
                byte(8 - end % 8);
            }
            if (offset % 8) {
                byte(0x25);
                word((1u << width) - 1);
            }
            if (checked()) {
                // cmp byte ptr [r9+rax+256],0
                emit({0x41, 0x80, 0xbc, 0x01, 0, 1, 0, 0, 0});
                failures.push_back(branch(0x85));
            }
            emit({0x41, 0x0f, 0xb6, 0x04, 0x01}); // movzx eax,byte [r9+rax]
            emit({0x88, 0x42});
            byte(j);
            offset += width;
        }
        advance(1);
        resolve(branch(0x85), top);
    }
    Memory constant(const obj::Bytes& values) {
        return Memory::constant(image.constant(values, 32));
    }
    void shuffle(unsigned dst, unsigned table, unsigned selectors) {
        prefix(1, table, nullptr, 2, false, dst, selectors);
        byte(0x00);
        byte(0xc0 | (dst << 3) | selectors);
    }
    void blend(unsigned first, unsigned second, unsigned shift) {
        // Move one selector bit into the sign of every byte. Adjacent
        // bytes in the same word cannot affect each other's sign bit.
        prefix(1, 5);
        emit({0x71, 0xf0});
        byte(shift); // vpsllw ymm5,ymm0,shift
        prefix(1, first, nullptr, 3, false, first, second);
        byte(0x4c);
        byte(0xc0 | (first << 3) | second);
        byte(0x50); // vpblendvb
    }
    void lookup(unsigned sections) {
        // A byte shuffle is a 16-entry table per lane. Blend its
        // independent slices using the high bits of the original index.
        for (unsigned i = 0; i < sections; ++i) {
            obj::Bytes table(32);
            for (unsigned j = 0; j < 32; ++j) {
                unsigned ix = 16 * i + j % 16;
                if (ix < k.table.size())
                    table[j] = static_cast<uint8_t>(k.table[ix]);
            }
            memop(0x6f, 2, i + 1, 0, constant(table));
            shuffle(i + 1, i + 1, 0);
        }
        if (sections >= 2)
            blend(1, 2, 3);
        if (sections == 4) {
            blend(3, 4, 3);
            blend(1, 3, 2);
        }
    }
    // For two nibbles per byte the low product by 0x1001 duplicates
    // the low nibble at bits 12..15. One shift now orders both indices.
    void nibbles() {
        obj::Bytes scale;
        for (unsigned i = 0; i < 16; ++i)
            obj::put16(scale, 0x1001);
        auto block = [&](bool full) {
            wide = full;
            auto n = full ? 32 / outputs : 16 / outputs;
            emit({0x49, 0x83, 0xf8});
            byte(n);
            auto small = branch(0x82);
            auto top = bytes.size();
            Memory from{1, -1, 0, 0, {}};
            prefix(1, 0, &from, 2);
            byte(0x30);
            modrm(0, from); // vpmovzxbw
            memop(0xd5, 1, 0, 0, constant(scale));
            prefix(1, 0);
            emit({0x71, 0xd0, 0x04}); // vpsrlw
            lookup(1);
            memop(0x7f, 2, 1, 0, Memory{2, -1, 0, 0, {}});
            advance(n);
            if (full) {
                emit({0x49, 0x83, 0xf8});
                byte(n);
                resolve(branch(0x83), top);
                emit({0xc5, 0xf8, 0x77});
            }
            here(small);
        };
        vex = true;
        block(true);
        block(false);
    }
    Memory splat(unsigned value) {
        return constant(obj::Bytes(32, static_cast<uint8_t>(value)));
    }
    void translation(unsigned dst, detail::Translation t) {
        if (!t.add)
            memop(0x6f, 2, dst, 0, splat(t.amount));
        else if (!t.amount)
            regop(0x6f, 1, dst, 0, 0);
        else
            memop(0xfc, 1, dst, 0, splat(t.amount)); // vpaddb
    }
    void interval(unsigned first, unsigned length) {
        // Unsigned membership in [first,first+length) becomes one
        // signed comparison after moving 'first' to signed -128.
        if (length == 1)
            memop(0x74, 1, 2, 0, splat(first));
        else {
            memop(0xfc, 1, 2, 0, splat(128 - first));
            memop(0x6f, 2, 3, 0, splat(128 + length));
            regop(0x64, 1, 2, 3, 2); // vpcmpgtb
        }
    }
    bool translate() {
        auto plan = detail::ranges(std::string_view(k.table).substr(0, 256));
        if (!plan)
            return false;
        unsigned first = 0, invalid = 0;
        if (checked()) {
            // One cyclic interval covers both ends of a checked range.
            // A disconnected set of invalid bytes uses the scalar map.
            auto bad = [&](unsigned i) { return k.table[256 + (i & 255)] != 0; };
            unsigned starts = 0;
            for (unsigned i = 0; i < 256; ++i)
                if (bad(i)) {
                    if (!bad(i + 255)) {
                        first = i;
                        ++starts;
                    }
                    ++invalid;
                }
            if (starts != 1)
                return false;
        }
        emit({0x49, 0x83, 0xf8, 32});
        auto small = branch(0x82);
        vex = wide = true;
        if (checked())
            regop(0xef, 1, 5, 5, 5); // vpxor
        auto top = bytes.size();
        memop(0x6f, 2, 0, 0, Memory{1, -1, 0, 0, {}});
        if (checked()) {
            interval(first, invalid);
            regop(0xeb, 1, 5, 5, 2); // vpor any bad lane
        }
        translation(1, plan->base);
        for (const auto& band : plan->bands) {
            interval(band.first, band.length);
            translation(4, band.value);
            prefix(1, 1, nullptr, 3, false, 1, 4);
            emit({0x4c, 0xcc, 0x20}); // vpblendvb ymm1,ymm1,ymm4,ymm2
        }
        memop(0x7f, 2, 1, 0, Memory{2, -1, 0, 0, {}});
        advance(32);
        emit({0x49, 0x83, 0xf8, 32});
        resolve(branch(0x83), top);
        if (checked()) {
            prefix(1, 0, nullptr, 1, false, 0, 5);
            emit({0xd7, 0xc5}); // vpmovmskb eax,ymm5
        }
        emit({0xc5, 0xf8, 0x77});
        if (checked()) {
            emit({0x85, 0xc0});
            failures.push_back(branch(0x85));
        }
        here(small);
        return true;
    }
    bool blocks() {
        if (checked() || k.mode == ByteMode::value || k.mode == ByteMode::predicate)
            return translate();
        if (16 % outputs != 0)
            return false;
        const auto largest = *std::max_element(k.widths.begin(), k.widths.end());
        if (largest > 6)
            return false;
        if (std::ranges::all_of(k.widths, [](auto w) { return w == 4; })) {
            nibbles();
            return true;
        }
        const unsigned half = (16 / outputs) * k.input_bytes, cells = 32 / outputs;
        const unsigned load_size = half < 4 ? 4u : half < 8 ? 8u : 16u;
        const bool broadcast = 2 * half == load_size;
        obj::Bytes select, first, second, even, odd;
        // Put both source fields in one 16-bit lane. Per-lane powers of
        // two lower variable right shifts to unsigned high products and
        // variable left shifts to low products. Reject pairs spanning
        // three bytes and leave them to the general scalar lowering.
        for (unsigned i = 0, bit = 0; i < 32; i += 2) {
            const unsigned a = k.widths[i % outputs], b = k.widths[(i + 1) % outputs];
            const unsigned end = bit % 8 + a + b;
            if (end > 16)
                return false;
            const auto used = end > 8 ? 16u : 8u;
            auto at = (bit / 8) % half;
            if (i >= 16)
                at += load_size - half;
            select.push_back(static_cast<uint8_t>(at + unsigned(end > 8)));
            select.push_back(static_cast<uint8_t>(end > 8 ? at : 128u));
            obj::put16(first, static_cast<uint16_t>(1u << (16 - used + bit % 8 + a)));
            obj::put16(second, static_cast<uint16_t>(1u << (8 + end - used)));
            obj::put16(even, static_cast<uint16_t>((1u << a) - 1));
            obj::put16(odd, static_cast<uint16_t>(((1u << b) - 1) << 8));
            bit += a + b;
        }
        // Anchor the second load at the end of the current block.
        // Overlapping reads stay within this block even at the page edge.
        emit({0x49, 0x83, 0xf8});
        byte(cells);
        auto small = branch(0x82);
        auto top = bytes.size();
        vex = true;
        Memory low{1, -1, 0, 0, {}};
        Memory high{1, -1, 0, 2 * half - load_size, {}};
        if (broadcast) {
            wide = true;
            prefix(1, 0, &low, 2);
            byte(load_size == 16 ? 0x5a : load_size == 8 ? 0x59 : 0x58);
            modrm(0, low); // vbroadcasti128 or vpbroadcastq/d
        } else {
            wide = false;
            if (load_size == 16) {
                memop(0x6f, 2, 0, 0, low);
                wide = true;
                prefix(1, 0, &high, 3);
                byte(0x38);
                modrm(0, high);
                byte(1); // vinserti128
            } else {
                const auto op = load_size == 8 ? 0x7eu : 0x6eu;
                const auto mandatory = load_size == 8 ? 2u : 1u;
                memop(op, mandatory, 0, 0, low);
                memop(op, mandatory, 1, 0, high);
                wide = true;
                prefix(1, 0, nullptr, 3, false, 0, 1);
                emit({0x38, 0xc1, 1}); // vinserti128
            }
        }
        auto mask = constant(select);
        prefix(1, 0, &mask, 2);
        byte(0x00);
        modrm(0, mask);                         // vpshufb
        memop(0xe4, 1, 1, 0, constant(first));  // vpmulhuw
        memop(0xd5, 1, 0, 0, constant(second)); // vpmullw
        memop(0xdb, 1, 1, 1, constant(even));
        memop(0xdb, 1, 0, 0, constant(odd));
        regop(0xeb, 1, 0, 0, 1); // vpor
        lookup(largest > 5 ? 4u : largest > 4 ? 2u : 1u);
        memop(0x7f, 2, 1, 0, Memory{2, -1, 0, 0, {}});
        advance(cells);
        emit({0x49, 0x83, 0xf8});
        byte(cells);
        resolve(branch(0x83), top);
        emit({0xc5, 0xf8, 0x77}); // vzeroupper
        here(small);
        return true;
    }

  public:
    Fields(obj::Image& os, const ir::ByteMap& fields)
        : Pack(os), k(fields), outputs(static_cast<unsigned>(fields.widths.size())) {}
    void generate(Target target, Report& report) {
        if (!k.valid() || k.mode == ByteMode::digits)
            throw std::logic_error("invalid byte map");
        start(k.symbol, k.visible);
        const bool vectorized = !target.scalar && target.avx && target.avx2 && blocks();
        if (vectorized)
            report.avx = report.avx2 = true;
        emit({0x4d, 0x85, 0xc0});
        auto end = branch(0x84);
        one();
        here(end);
        emit({0x31, 0xc0, 0xc3}); // success
        if (!failures.empty()) {
            for (auto position : failures)
                here(position);
            emit({0xb8, 1, 0, 0, 0, 0xc3}); // nonzero requests ordered replay
        }
        finish();
        report.details.push_back(k.symbol + "  " + std::to_string(k.input_bytes) + " → " +
                                 std::to_string(outputs) + " byte cells  " +
                                 (vectorized ? "AVX2 + scalar tail" : "scalar"));
    }
};
} // namespace
void emit_byte_map(obj::Image& image, const ir::ByteMap& k, Target target, Report& report) {
    if (k.mode == ByteMode::digits)
        emit_byte_digits(image, k, target, report);
    else if (k.mode == ByteMode::expansion)
        emit_expansion(image, k, target, report);
    else
        Fields(image, k).generate(target, report);
}
} // namespace hap::x64
