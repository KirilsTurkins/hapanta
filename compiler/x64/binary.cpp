#include "x64/generate.hpp"
#include "x64/pack.hpp"

namespace hap::x64 {
namespace {
// Win64 leaf. RCX and RDX point to disjoint storage, R8 counts bytes
// and R9 is 2, 4 or 8. Every extent is a whole number of fields.
class SwapBytes final : public Pack {
    void block(unsigned width) {
        const auto batch = wide ? 32u : 16u;
        emit({0x49, 0x83, 0xf8});
        byte(batch);
        auto tail = branch(0x82);
        if (vex) {
            obj::Bytes indices(batch);
            for (unsigned i = 0; i < batch; ++i)
                indices[i] = uint8_t((i & 15u) ^ (width - 1));
            memop(0x6f, 2, 1, 0, Memory::constant(image.constant(indices, batch)));
        }
        const auto top = bytes.size();
        memop(0x6f, 2, 0, 0, Memory{1, -1, 0, 0, {}}); // movdqu
        if (vex) {
            prefix(1, 0, nullptr, 2);
            emit({0x00, 0xc1}); // vpshufb ymm0,ymm0,ymm1
        } else {
            copy(1, 0);
            emit({0x66, 0x0f, 0x71, 0xf0, 8, 0x66, 0x0f, 0x71, 0xd1, 8});
            regop(0xeb, 1, 0, 0, 1); // swap bytes in each word
            if (width > 2) {
                unsigned order = width == 4 ? 0xb1 : 0x1b;
                emit({0xf2, 0x0f, 0x70, 0xc0});
                byte(order); // pshuflw
                emit({0xf3, 0x0f, 0x70, 0xc0});
                byte(order); // pshufhw
            }
        }
        memop(0x7f, 2, 0, 0, Memory{2, -1, 0, 0, {}});
        emit({0x48, 0x83, 0xc1});
        byte(batch);
        emit({0x48, 0x83, 0xc2});
        byte(batch);
        emit({0x49, 0x83, 0xe8});
        byte(batch);
        emit({0x49, 0x83, 0xf8});
        byte(batch);
        resolve(branch(0x83), top);
        if (wide)
            emit({0xc5, 0xf8, 0x77});
        here(tail);
    }

    void fields(unsigned width, bool vectors) {
        if (vectors)
            block(width);
        emit({0x4d, 0x85, 0xc0});
        auto done = branch(0x84);
        const auto top = bytes.size();
        emit({0x49, 0x83, 0xe8});
        byte(width); // sub r8,width
        if (width == 2) {
            emit({0x42, 0x0f, 0xb7, 0x04, 0x01}); // movzx eax,word [rcx+r8]
            emit({0x66, 0xc1, 0xc0, 8});          // rol ax,8
            emit({0x66, 0x42, 0x89, 0x04, 0x02});
        } else {
            const unsigned rex = width == 8 ? 0x4a : 0x42;
            byte(rex);
            emit({0x8b, 0x04, 0x01});
            if (width == 8)
                byte(0x48);
            emit({0x0f, 0xc8}); // bswap rax/eax
            byte(rex);
            emit({0x89, 0x04, 0x02});
        }
        emit({0x4d, 0x85, 0xc0});
        resolve(branch(0x85), top);
        here(done);
        byte(0xc3);
    }

  public:
    explicit SwapBytes(obj::Image& os) : Pack(os) {}
    void generate(const ir::Kernel& k, Target target, Report& report) {
        start(k.symbol);
        wide = vex = target.avx && target.avx2 && !target.scalar;
        emit({0x41, 0x83, 0xf9, 4});
        auto two = branch(0x82), eight = branch(0x87);
        fields(4, !target.scalar);
        here(two);
        fields(2, !target.scalar);
        here(eight);
        fields(8, !target.scalar);
        finish();
        if (vex)
            report.avx = report.avx2 = true;
        report.details.push_back(k.symbol + "  binary byte order  " +
                                 (vex             ? "AVX2"
                                  : target.scalar ? "scalar"
                                                  : "SSE2"));
    }
};
} // namespace
void emit_swap_bytes(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    SwapBytes(image).generate(k, target, report);
}
} // namespace hap::x64
