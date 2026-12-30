#include "x64/generate.hpp"
#include "x64/pack.hpp"

namespace hap::x64 {
namespace {
// RCX is input, RDX is a private result or null for a length query.
// R8 is remaining input, R9 is the table and R10 is bytes produced.
class Expansion : public Pack {
    const ir::ByteMap& k;
    Memory constant(const obj::Bytes& values) {
        return Memory::constant(image.constant(values, 32));
    }
    void one(bool write) {
        emit({0x0f, 0xb6, 0x01}); // movzx eax,byte [rcx]
        if (write) {
            emit({0x4d, 0x8b, 0x1c, 0xc1}); // mov r11,[r9+rax*8]
            emit({0x4e, 0x89, 0x1c, 0x12}); // mov [rdx+r10],r11
        }
        emit({0x41, 0x0f, 0xb6, 0x84, 0x01});
        word(2048); // movzx eax,byte [r9+rax+2048]
        emit({0x49, 0x01, 0xc2, 0x48, 0xff, 0xc1, 0x49, 0xff, 0xc8});
    }
    void loop(bool write) {
        if (!vex) {
            const auto head = bytes.size();
            one(write);
            resolve(branch(0x85), head);
            return;
        }
        // Cover the leading remainder before the aligned count of
        // full blocks. Each input byte belongs to just one block.
        emit({0x41, 0xf6, 0xc0, 31});
        const auto prefix_tail = branch(0x85);
        const auto head = bytes.size();
        memop(0x6f, 2, 0, 0, Memory{1, -1, 0, 0, {}});
        // Each low nibble selects eight bits of the identity set.
        // PSHUFB clears the result for all non-ASCII inputs. The high
        // nibble selects a single bit within the chosen mask.
        prefix(1, 1);
        emit({0x71, 0xd0, 4}); // vpsrlw ymm1,ymm0,4
        memop(0xdb, 1, 1, 1, constant(obj::Bytes(32, 15)));
        prefix(1, 3, nullptr, 2, false, 1, 1);
        emit({0x00, 0xc9}); // vpshufb ymm1,ymm3,ymm1
        prefix(1, 4, nullptr, 2, false, 2, 0);
        emit({0x00, 0xd0});      // vpshufb ymm2,ymm4,ymm0
        regop(0xdb, 1, 2, 2, 1); // vpand
        regop(0x74, 1, 2, 2, 5); // vpcmpeqb with zero
        regop(0xd7, 1, 0, 0, 2); // vpmovmskb
        emit({0x85, 0xc0});
        auto changed = branch(0x85);
        if (write)
            memop(0x7f, 2, 0, 0, Memory{2, 10, 0, 0, {}});
        emit({0x48, 0x83, 0xc1, 32, 0x49, 0x83, 0xc2, 32, 0x49, 0x83, 0xe8, 32});
        resolve(branch(0x85), head);
        auto done = branch(0);
        here(prefix_tail);
        here(changed);
        auto tail = bytes.size();
        one(write);
        emit({0x41, 0xf6, 0xc0, 31});
        resolve(branch(0x85), tail);
        emit({0x4d, 0x85, 0xc0});
        resolve(branch(0x85), head);
        here(done);
    }

  public:
    Expansion(obj::Image& os, const ir::ByteMap& map) : Pack(os), k(map) {}
    void generate(Target target, Report& report) {
        if (k.mode != ByteMode::expansion || !k.valid())
            throw std::logic_error("invalid byte expansion");
        start(k.symbol, false);
        obj::Bytes table(k.table.begin(), k.table.end());
        table.insert(table.end(), k.widths.begin(), k.widths.end());
        emit({0x45, 0x31, 0xd2, 0x4d, 0x85, 0xc0}); // xor r10d,r10d, test r8,r8
        auto empty = branch(0x84);
        emit({0x4c, 0x8d, 0x0d});
        ref(image.constant(table, 32));
        obj::Bytes high(32), low(32);
        unsigned unchanged = 0;
        for (unsigned i = 0; i < 128; ++i)
            if (k.widths[i] == 1 && uint8_t(k.table[8 * i]) == i) {
                low[i & 15] |= uint8_t(1u << (i >> 4));
                ++unchanged;
            }
        if (!target.scalar && target.avx && target.avx2 && unchanged >= 8) {
            vex = wide = true;
            report.avx = report.avx2 = true;
            for (unsigned i = 0; i < 16; ++i) {
                high[i] = high[i + 16] = uint8_t(1u << i);
                low[i + 16] = low[i];
            }
            memop(0x6f, 2, 3, 0, constant(high));
            memop(0x6f, 2, 4, 0, constant(low));
            regop(0xef, 1, 5, 5, 5);
        }
        emit({0x48, 0x85, 0xd2});
        auto measure = branch(0x84);
        loop(true);
        auto done = branch(0);
        here(measure);
        loop(false);
        here(done);
        clear_high();
        here(empty);
        emit({0x4c, 0x89, 0xd0, 0xc3}); // return r10
        finish();
        report.details.push_back(k.symbol + "  variable byte output  " +
                                 (vex ? "AVX2 identity blocks + word stores" : "scalar word stores"));
    }
};
} // namespace
void emit_expansion(obj::Image& image, const ir::ByteMap& k, Target target, Report& report) {
    Expansion(image, k).generate(target, report);
}
} // namespace hap::x64
