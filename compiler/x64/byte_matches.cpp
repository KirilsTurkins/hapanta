#include "x64/byte_compare.hpp"

namespace hap::x64 {
namespace {
// A filter returns dense flags or a <=64 element mask, low bit first.
// Overlapping the last vector avoids masked reads and keeps a partial
// block entirely inside the borrowed range.
class ByteMatches final : public ByteCondition {
    void block(unsigned width, bool repeat) {
        wide = width == 32;
        emit({0x41, 0x83, 0xf9});
        byte(width);
        auto shorter = branch(0x82);
        broadcast();
        mask(false);
        emit({0x41, 0x83, 0xe9});
        byte(width); // r9d = last valid vector start
        auto done = branch(0x84);
        size_t loop = 0;
        if (repeat) {
            emit({0x31, 0xc9});
            loop = bytes.size();
            emit({0x83, 0xc1, 16, 0x44, 0x39, 0xc9, 0x41, 0x0f, 0x47, 0xc9}); // clamp offset to r9d
        } else
            emit({0x44, 0x89, 0xc9});
        mask(true);
        emit({0x49, 0xd3, 0xe0, 0x4c, 0x09, 0xc0}); // shl r8,cl and or rax,r8
        if (repeat) {
            emit({0x44, 0x39, 0xc9});
            resolve(branch(0x82), loop);
        }
        here(done);
        if (wide)
            emit({0xc5, 0xf8, 0x77});
        byte(0xc3);
        here(shorter);
    }
    void scalar_test() {
        if (bits) {
            emit({0x4c, 0x8d, 0x15}); // lea r10,[rip+bitmap]
            ref(image.constant(obj::Bytes(bits->begin(), bits->end()), 4));
        } else if (!range)
            emit({0x0f, 0xb6, 0x09});
    }
    // Return the SETcc opcode. For a lookup the unsigned byte is a
    // bit offset 0..255, so even the final dword is wholly in bounds.
    uint8_t test_byte() {
        if (!range && !bits) {
            emit({0x42, 0x38, 0x0c, 0x0a}); // cmp [rdx+r9],cl
            constexpr uint8_t set[]{0x94, 0x95, 0x92, 0x96, 0x97, 0x93};
            return set[unsigned(k.predicate)];
        }
        emit({0x42, 0x0f, 0xb6, 0x0c, 0x0a}); // movzx ecx,[rdx+r9]
        if (bits) {
            emit({0x41, 0x0f, 0xa3, 0x0a}); // bt [r10],ecx
        } else {
            if (range->keep != 255)
                emit({0x80, 0xe1, range->keep});
            if (range->first)
                emit({0x80, 0xe9, range->first});
            emit({0x80, 0xf9, range->length});
        }
        return 0x92;
    }
    void tail() {
        emit({0x31, 0xc0, 0x45, 0x85, 0xc9}); // xor eax,eax and test r9d
        const auto empty = branch(0x84);
        scalar_test();
        if (!range && !bits)
            emit({0x45, 0x31, 0xc0});
        auto loop = bytes.size();
        emit({0x41, 0xff, 0xc9});
        auto cc = test_byte();
        if (cc == 0x92)
            emit({0x48, 0x11, 0xc0}); // adc rax,rax adds the carry to the mask
        else {
            emit({0x41, 0x0f, cc, 0xc0});
            emit({0x49, 0x8d, 0x04, 0x40}); // lea rax,[r8+rax*2]
        }
        emit({0x45, 0x85, 0xc9});
        resolve(branch(0x85), loop);
        here(empty);
        byte(0xc3);
    }
    // The full flag result is byte-addressable, with canonical 0/1
    // values. Only the final vector may overlap. The source and result
    // never alias, so every load and store remains in bounds.
    void flags(unsigned width) {
        wide = width == 32;
        emit({0x49, 0x83, 0xf9});
        byte(width);
        auto shorter = branch(0x82);
        broadcast();
        if (!bits)
            memop(0x6f, 2, 4, 0, lanes(1));
        emit({0x49, 0x83, 0xe9});
        byte(width);        // last safe vector offset
        emit({0x31, 0xc9}); // ecx = 0
        auto top = bytes.size();
        const auto inverse = compare_bytes(Memory{2, 1, 0, 0, {}});
        if (bits) {
            regop(0xef, 1, 1, 1, 1);
            regop(0xf8, 1, 0, 1, 0); // 0 - (0 or -1) gives a canonical flag
        } else
            regop(inverse ? 0xdf : 0xdb, 1, 0, 0, 4); // pandn / pand
        memop(0x7f, 2, 0, 0, Memory{8, 1, 0, 0, {}});
        emit({0x4c, 0x39, 0xc9}); // cmp rcx,r9
        auto done = branch(0x84);
        emit({0x48, 0x83, 0xc1});
        byte(width);
        emit({0x4c, 0x39, 0xc9, 0x49, 0x0f, 0x47, 0xc9}); // clamp to last
        resolve(branch(0), top);
        here(done);
        if (wide)
            emit({0xc5, 0xf8, 0x77});
        emit({0x31, 0xc0, 0xc3});
        here(shorter);
    }
    void flag_tail() {
        emit({0x4d, 0x85, 0xc9});
        auto empty = branch(0x84);
        scalar_test();
        auto top = bytes.size();
        emit({0x49, 0xff, 0xc9});
        auto cc = test_byte();
        emit({0x43, 0x0f, cc, 0x04, 0x08}); // setcc [r8+r9]
        emit({0x4d, 0x85, 0xc9});
        resolve(branch(0x85), top);
        here(empty);
        emit({0x31, 0xc0, 0xc3});
    }

  public:
    using ByteCondition::ByteCondition;
    void generate(Target target, Report& report) {
        const bool full = k.algorithm == ir::Algorithm::flags;
        if ((!full && k.algorithm != ir::Algorithm::matches) || k.combine != ir::Combine::single ||
            k.visible || k.predicate > P::ge)
            throw std::logic_error("invalid byte predicate");
        start(k.symbol);
        vex = target.avx && target.avx2 && !target.scalar;
        if (vex) {
            if (full)
                flags(32);
            else
                block(32, false);
            report.avx = report.avx2 = true;
        }
        if (!target.scalar && (!bits || vex)) {
            if (full)
                flags(16);
            else
                block(16, !vex);
        }
        if (full)
            flag_tail();
        else
            tail();
        finish();
        report.details.push_back(k.symbol + (bits ? "  byte bitmap" : "") +
                                 (full ? "  dense byte flags  " : "  64-bit byte masks  ") +
                                 (vex                       ? "AVX2"
                                  : (target.scalar || bits) ? "scalar"
                                                            : "SSE2"));
    }
};
} // namespace

void value_code::ByteClasses::emit(obj::Image& image, Target target, Report& report) const {
    for (const auto& [filter, names] : symbols) {
        auto generate = [&](const std::string& symbol, ir::Algorithm algorithm) {
            if (symbol.empty())
                return;
            ir::Kernel kernel;
            kernel.symbol = symbol;
            kernel.algorithm = algorithm;
            ByteMatches(image, kernel, &filter).generate(target, report);
        };
        generate(names.masks, ir::Algorithm::matches);
        generate(names.dense, ir::Algorithm::flags);
    }
    emit_reductions(image, target, report);
}
void emit_byte_matches(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    ByteMatches(image, k).generate(target, report);
}
} // namespace hap::x64
