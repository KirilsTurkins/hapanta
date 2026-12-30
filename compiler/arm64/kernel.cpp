#include "arm64/encoder.hpp"
#include "arm64/generate.hpp"

#include <algorithm>
#include <bit>

namespace hap::arm64 {
namespace {
using namespace ir;

// Keep groups of independent cells in caller-saved registers. A term can
// reuse an input's register on its last edge, including repeated operands.
std::vector<unsigned> registers(const Kernel& k) {
    std::vector<unsigned> uses(k.nodes.size()), assignment;
    for (const auto& t : k.nodes) {
        if (arity(t.op))
            ++uses.at(t.a);
        if (arity(t.op) >= 2)
            ++uses.at(t.b);
    }
    ++uses.at(k.result);
    // W4-W8 and W10-W15. X9 is the fault index. Floating-point maps
    // use V0-V7 and V16-V31, leaving the preserved registers untouched.
    uint32_t available = k.type == Element::i32 ? 0xfdf0u : 0xffff00ffu;
    auto last = [&](unsigned i) {
        if (!--uses.at(i))
            available |= 1u << assignment.at(i);
    };
    for (const auto& t : k.nodes) {
        if (arity(t.op))
            last(t.a);
        if (arity(t.op) >= 2)
            last(t.b);
        if (!available)
            return {};
        const auto reg = static_cast<unsigned>(std::countr_zero(available));
        if (uses[assignment.size()])
            available &= available - 1;
        assignment.push_back(reg);
    }
    return assignment;
}

bool supported(const Term& term, Element type) {
    using enum Op;
    if (term.op == third)
        return false;
    if (type == Element::i32)
        return integer_operation(term.op);
    switch (term.op) {
    case left:
    case right:
    case literal:
    case add:
    case sub:
    case mul:
    case div:
    case neg:
    case abs:
    case root:
        return true;
    default:
        return false;
    }
}

// Private ABI used by the fixed-width byte codecs. x0 and x1 are
// disjoint byte spans, x2 is the byte count, x3 is the element width.
// Treat floating-point inputs as raw bits, including NaNs and signed zero.
class SwapBytes final : public Encoder {
    void block(unsigned width, bool vector) {
        if (vector) {
            insn(0xf100405f);                                                     // cmp x2, #16
            const auto tail = insn(0x54000003);                                   // b.lo
            const auto loop = insn(0x3cc10400);                                   // ldr q0, [x0], #16
            insn(width == 2 ? 0x4e201800 : width == 4 ? 0x6e200800 : 0x4e200800); // rev16/32/64
            insn(0x3c810420);                                                     // str q0, [x1], #16
            insn(0xd1004042);                                                     // sub x2, x2, #16
            insn(0xf100405f);                                                     // cmp x2, #16
            patch(insn(0x54000002), loop);                                        // b.hs
            here(tail);
        }
        // The runtime has already checked that bytes is a multiple of width.
        const auto done = insn(0xb4000002); // cbz x2
        const auto loop = code.size();
        insn(width == 2 ? 0x78402404 : width == 4 ? 0xb8404404 : 0xf8408404); // ldr w4/x4, [x0], width
        insn(width == 2 ? 0x5ac00484 : width == 4 ? 0x5ac00884 : 0xdac00c84); // rev
        insn(width == 2 ? 0x78002424 : width == 4 ? 0xb8004424 : 0xf8008424); // str w4/x4, [x1], width
        insn(0xf1000042 | (width << 10));                                     // subs x2, x2, width
        patch(insn(0x54000001), loop);                                        // b.ne
        here(done);
        ret();
    }

  public:
    explicit SwapBytes(obj::Image& object) : Encoder(object) {}
    void generate(const Kernel& k, Target target, Report& report) {
        const auto begin = start(k.symbol);
        insn(0xf100107f);                    // cmp x3, #4
        const auto two = insn(0x54000003);   // b.lo
        const auto eight = insn(0x54000008); // b.hi
        block(4, !target.scalar);
        here(two);
        block(2, !target.scalar);
        here(eight);
        block(8, !target.scalar);
        if (!target.scalar)
            ++report.neon_kernels;
        report.details.push_back(k.symbol + "  byte order 2/4/8" + (target.scalar ? " scalar" : " NEON") +
                                 " bytes=" + std::to_string(code.size() - begin));
    }
};

// A lane accumulates one output in source order. The other lanes start
// one cell later, so loads overlap without reading past the right halo.
// Fixed kernels take the input count in x3. Dynamic ones receive a pointer
// to the worker's {width, output count} in x3.
class MovingSum final : public Encoder {
    const bool wide;
    const unsigned cell;
    const unsigned width;
    bool unroll() const {
        return width && width <= 8;
    }

    void group(unsigned lanes) {
        const bool vector = lanes > 1;
        const auto add = (vector ? 0x4e21d400u : 0x1e212800u) | (wide ? 1u << 22 : 0u);
        if (unroll()) {
            insn(vector ? 0x3dc00020 : wide ? 0xfd400020 : 0xbd400020); // ldr q/d/s0, [x1]
            for (unsigned j = 1; j < width; ++j) {
                if (vector)
                    insn(0x3cc00021 | ((j * cell) << 12)); // ldur q1, [x1, #bytes]
                else
                    insn((wide ? 0xfd400021u : 0xbd400021u) | (j << 10));
                insn(add);
            }
        } else {
            // The input advances by one cell per term, even in a vector loop.
            const auto load = (vector ? 0x3cc004a0u : wide ? 0xfc4004a0u : 0xbc4004a0u) | (cell << 12);
            copy(5, 1);
            copy(6, 4);
            insn(load);                        // ldr q/d/s0, [x5], #cell
            insn(0xf10004c6);                  // subs x6, x6, #1
            const auto one = insn(0x54000000); // b.eq
            const auto more = insn(load | 1);
            insn(add);
            insn(0xf10004c6);
            patch(insn(0x54000001), more); // b.ne
            here(one);
        }
        insn(vector ? 0x3c810440 : wide ? 0xfc008440 : 0xbc004440); // str q/d/s0, [x2], #bytes
        insn(0x91000021 | ((cell * lanes) << 10));
        insn(0xf1000063 | (lanes << 10)); // subs x3, x3, #lanes
    }

  public:
    MovingSum(obj::Image& image, const Kernel& k)
        : Encoder(image), wide(k.type == Element::f64), cell(wide ? 8u : 4u), width(k.width) {}
    void generate(const Kernel& k, Target target, Report& report) {
        const auto begin = start(k.symbol, k.visible);
        size_t empty;
        if (width) {
            insn(0xf1000063 | ((width - 1) << 10)); // subs x3, x3, #(width - 1)
            empty = insn(0x54000009);               // b.ls, including unsigned underflow
            if (!unroll())
                literal(4, width);
        } else {
            insn(0xa9400c64);         // ldp x4, x3, [x3]
            empty = insn(0xb4000004); // cbz x4
        }
        const auto lanes = target.scalar ? 1u : 16u / cell;
        if (lanes > 1) {
            ++report.neon_kernels;
            const auto loop = insn(0xf100007f | (lanes << 10)); // cmp x3, #lanes
            const auto tail = insn(0x54000003);                 // b.lo
            group(lanes);
            patch(insn(0x14000000), loop);
            here(tail);
        }
        const auto done = insn(0xb4000003);
        const auto loop = code.size();
        group(1);
        patch(insn(0x54000001), loop);
        here(empty);
        here(done);
        ret();
        report.details.push_back(k.symbol + (wide ? "  f64 " : "  f32 ") +
                                 (width ? "moving sum" : "dynamic moving sum") +
                                 (lanes > 1 ? " NEON" : " scalar") + " lanes=" + std::to_string(lanes) +
                                 " bytes=" + std::to_string(code.size() - begin));
    }
};

class Map final : public Encoder {
    const Kernel& kernel;
    const std::vector<unsigned> regs;
    const bool wide;
    std::vector<std::pair<size_t, unsigned>> failures;

    void advance(unsigned count) {
        const auto bytes = count * (wide ? 8u : 4u);
        if (!kernel.monad && !kernel.broadcast)
            insn(0x91000000 | (bytes << 10)); // add x0, x0, bytes
        insn(0x91000021 | (bytes << 10));
        insn(0x91000042 | (bytes << 10));
    }
    void floating(bool vector) {
        const auto size = wide ? 1u << 22 : 0u;
        for (size_t i = 0; i < kernel.nodes.size(); ++i) {
            const auto& t = kernel.nodes[i];
            const unsigned rd = regs[i];
            if (t.op == Op::left || t.op == Op::right) {
                const auto base = t.op == Op::left ? 0u : 1u;
                const auto load = !vector                ? (wide ? 0xfd400000u : 0xbd400000u)
                                  : kernel.uniform(t.op) ? (wide ? 0x4d40cc00u : 0x4d40c800u)
                                                         : 0x3dc00000u;
                insn(load | (base << 5) | rd);
                continue;
            }
            if (t.op == Op::literal) {
                literal(10, t.bits);
                const auto move =
                    vector ? (wide ? 0x4e080c00u : 0x4e040c00u) : (wide ? 0x9e670000u : 0x1e270000u);
                insn(move | (10 << 5) | rd);
                continue;
            }
            auto form = rd | (regs.at(t.a) << 5) | size;
            if (arity(t.op) == 2)
                form |= regs.at(t.b) << 16;
            switch (t.op) {
            case Op::add:
                insn((vector ? 0x4e20d400 : 0x1e202800) | form);
                break;
            case Op::sub:
                insn((vector ? 0x4ea0d400 : 0x1e203800) | form);
                break;
            case Op::mul:
                insn((vector ? 0x6e20dc00 : 0x1e200800) | form);
                break;
            case Op::div:
                insn((vector ? 0x6e20fc00 : 0x1e201800) | form);
                break;
            case Op::root:
                insn((vector ? 0x6ea1f800 : 0x1e21c000) | form);
                break;
            case Op::abs:
                insn((vector ? 0x4ea0f800 : 0x1e20c000) | form);
                break;
            case Op::neg:
                insn((vector ? 0x6ea0f800 : 0x1e214000) | form);
                break;
            default:
                throw std::logic_error("unsupported ARM64 floating-point term");
            }
        }
        insn((vector ? 0x3d800040u : wide ? 0xfd000040u : 0xbd000040u) | regs.at(kernel.result));
    }

    void integer() {
        for (unsigned i = 0; i < kernel.nodes.size(); ++i) {
            const auto& t = kernel.nodes[i];
            const unsigned d = regs[i], a = arity(t.op) ? regs.at(t.a) : 0,
                           b = arity(t.op) == 2 ? regs.at(t.b) : 0;
            const auto form = (b << 16) | (a << 5) | d;
            switch (t.op) {
            case Op::left:
                insn(0xb9400000 | d);
                break;
            case Op::right:
                insn(0xb9400020 | d);
                break;
            case Op::literal:
                literal(d, static_cast<uint32_t>(t.bits));
                break;
            case Op::add:
                insn(0x2b000000 | form);
                break; // adds
            case Op::sub:
                insn(0x6b000000 | form);
                break; // subs
            case Op::mul:
                insn(0x9b207c00 | form);                 // smull
                insn(0xeb20c01f | (d << 16) | (d << 5)); // cmp xd, wd, sxtw
                break;
            case Op::abs:
                insn(0x7100001f | (a << 5));
                copy(d, a);
                insn(0x54000065); // b.pl past negation and overflow test
                [[fallthrough]];
            case Op::neg:
                insn(0x6b0003e0 | (a << 16) | d);
                break; // negs
            case Op::sign:
                insn(0x7100001f | (a << 5));     // cmp wa, #0
                insn(0x1a9fd7e0 | d);            // cset wd, gt
                insn(0x5a9fa000 | (d << 5) | d); // csinv wd, wd, wzr, ge
                break;
            case Op::minimum:
            case Op::maximum:
                insn(0x6b00001f | (b << 16) | (a << 5));
                insn((t.op == Op::minimum ? 0x1a80b000u : 0x1a80c000u) | form);
                break;
            case Op::bit_and:
                insn(0x0a000000 | form);
                break;
            case Op::bit_or:
                insn(0x2a000000 | form);
                break;
            case Op::bit_xor:
                insn(0x4a000000 | form);
                break;
            case Op::bit_not:
                insn(0x2a2003e0 | (a << 16) | d);
                break;
            default:
                throw std::logic_error("unsupported ARM64 integer term");
            }
            if (checks_overflow(t.op))
                failures.emplace_back(insn(t.op == Op::mul ? 0x54000001 : 0x54000006), i + 1); // ne / vs
        }
        insn(0xb9000040 | regs.at(kernel.result));
    }

  public:
    Map(obj::Image& image, const Kernel& k)
        : Encoder(image), kernel(k), regs(registers(k)), wide(k.type == Element::f64) {}
    void generate(Target target, Report& report) {
        const auto begin = start(kernel.symbol, kernel.visible);
        const bool checked = kernel.type == Element::i32;
        const auto lanes = target.scalar || checked ? 1u : wide ? 2u : 4u;
        if (checked)
            copy(9, 31);
        if (lanes > 1) {
            ++report.neon_kernels;
            const auto loop = insn(0xf100007f | (lanes << 10)); // cmp x3, lanes
            const auto tail = insn(0x54000003);                 // b.lo
            floating(true);
            advance(lanes);
            insn(0xd1000063 | (lanes << 10));
            patch(insn(0x14000000), loop);
            here(tail);
        }
        const auto done = insn(0xb4000003); // cbz x3
        const auto loop = code.size();
        if (checked) {
            integer();
            insn(0x91000529); // add x9, x9, #1
        } else
            floating(false);
        advance(1);
        insn(0xf1000463); // subs x3, x3, #1
        patch(insn(0x54000001), loop);
        here(done);
        if (checked)
            copy(0, 31);
        ret();
        for (const auto& [branch, term] : failures) {
            here(branch);
            insn(0xd370bd20); // lsl x0, x9, #16
            literal(10, term);
            insn(0xaa0a0000);
            ret();
        }
        report.details.push_back(kernel.symbol +
                                 (checked ? "  i32 checked map"
                                  : wide  ? "  f64 map"
                                          : "  f32 map") +
                                 (lanes > 1 ? " NEON" : " scalar") + " lanes=" + std::to_string(lanes) +
                                 " bytes=" + std::to_string(code.size() - begin));
    }
};
} // namespace

bool supports_kernel(const ir::Kernel& k) {
    if (k.algorithm == ir::Algorithm::swap_bytes)
        return true;
    if (k.algorithm == ir::Algorithm::window || k.algorithm == ir::Algorithm::sliding_sum)
        return k.type == ir::Element::f32 || k.type == ir::Element::f64;
    if (k.algorithm != ir::Algorithm::map || k.type == ir::Element::u8 || k.third != ir::Third::none ||
        k.guarded() || k.nodes.empty() || k.nodes.size() > 65535)
        return false;
    return std::ranges::all_of(k.nodes, [&](const auto& t) { return supported(t, k.type); }) &&
           !registers(k).empty();
}
void emit_kernel(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    if (k.algorithm == ir::Algorithm::swap_bytes)
        SwapBytes(image).generate(k, target, report);
    else if (k.algorithm == ir::Algorithm::window || k.algorithm == ir::Algorithm::sliding_sum)
        MovingSum(image, k).generate(k, target, report);
    else
        Map(image, k).generate(target, report);
}
} // namespace hap::arm64
