#include "x64/generate.hpp"
#include "x64/word_vectors.hpp"
#include "x64/state_pairs.hpp"
#include "x64/record_states.hpp"

#include <algorithm>
#include <bit>
#include <utility>

namespace hap::x64 {
namespace {
using S = ir::StepOp;

// For ordered loops RCX is the state, RDX the input, R8 the destination,
// R9 the length and R10 the current index. RAX/R11 are scratch. XMM0
// through XMM4 hold live intermediates across operations. Independent
// maps may also have an AVX2 prefix with saved nonvolatile registers.
class Recurrence : public WordVectors {
    ir::Recurrence k;
    std::vector<int> slots;
    std::vector<std::pair<size_t, unsigned>> failures;
    void read(Scalar t, bool seed, bool right) {
        const auto size = scalar_width(t);
        const auto rex =
            0x40u | (size == 4 && !signed_scalar(t) ? 0u : 8u) | (seed ? 0u : 2u) | (right ? 4u : 0u);
        if (rex != 0x40)
            byte(rex);
        if (size <= 2) {
            byte(0x0f);
            byte((signed_scalar(t) ? 0xbeu : 0xb6u) + unsigned(size == 2));
        } else
            byte(size == 4 && signed_scalar(t) ? 0x63 : 0x8b);
        if (seed)
            byte(0x09); // rcx,[rcx]
        else {
            byte(right ? 0x1c : 0x04);                            // r11 or rax
            byte((unsigned(std::countr_zero(size)) << 6) | 0x12); // [rdx+r10*width]
        }
    }
    void store() {
        const auto size = scalar_width(k.shape.state);
        if (size == 2)
            byte(0x66);
        byte((size == 8 ? 0x49u : 0x41u) | (k.shape.scan ? 2u : 0u));
        byte(size == 1 ? 0x88 : 0x89);
        if (k.shape.scan) {
            byte(0x0c);
            byte((unsigned(std::countr_zero(size)) << 6) | 0x10); // [r8+r10*width],rcx
        } else
            byte(0x08); // [r8],rcx
    }
    void immediate(uint64_t bits, bool right) {
        if (bits <= UINT32_MAX) {
            if (right)
                byte(0x41);
            byte(right ? 0xbb : 0xb8);
            word(static_cast<uint32_t>(bits));
        } else {
            byte(right ? 0x49 : 0x48);
            byte(right ? 0xbb : 0xb8);
            word(static_cast<uint32_t>(bits));
            word(static_cast<uint32_t>(bits >> 32));
        }
    }
    // Every independent word map receives two base pointers and two
    // strides. A zero stride broadcasts a scalar without a repeated load
    // from an expanded array. RAX carries the selected result.
    void read_word(Scalar t, bool left, bool right) {
        const auto size = word_width(t);
        const unsigned rex = 0x40u | (size == 4 && !signed_scalar(t) ? 0u : 8u) | (right ? 4u : 0u);
        if (rex != 0x40)
            byte(rex);
        if (size <= 2) {
            byte(0x0f);
            byte((signed_scalar(t) ? 0xbeu : 0xb6u) + unsigned(size == 2));
        } else
            byte(size == 4 && signed_scalar(t) ? 0x63 : 0x8b);
        byte((right ? 0x18u : 0u) | (left ? 1u : 2u));
    }
    void retype(Scalar from, Scalar to) {
        if (signed_scalar(from) == signed_scalar(to) || word_width(to) == 8)
            return;
        if (word_width(to) == 4) {
            if (signed_scalar(to))
                emit({0x48, 0x63, 0xc0});
            else
                emit({0x89, 0xc0});
        } else {
            if (signed_scalar(to))
                byte(0x48);
            byte(0x0f);
            byte((signed_scalar(to) ? 0xbeu : 0xb6u) + unsigned(word_width(to) == 2));
            byte(0xc0);
        }
    }
    void load(unsigned id, bool right = false) {
        const auto& node = k.code[id];
        switch (node.op) {
        case S::state:
            if (k.shape.mapping())
                return read_word(node.type, true, right);
            if (k.record()) {
                byte(right ? 0x4c : 0x48);
                byte(0x8b);
                byte(right ? 0x59 : 0x41);
                byte((id ? id - 1 : 0) * 8); // [rcx+field*8]
                break;
            }
            if (right)
                emit({0x49, 0x89, 0xcb});
            else
                emit({0x48, 0x89, 0xc8});
            break;
        case S::input:
            if (k.shape.mapping())
                return read_word(node.type, false, right);
            if (!k.shape.countdown)
                read(node.type, false, right);
            else if (right)
                emit({0x49, 0x89, 0xd3}); // r11 = counter
            else
                emit({0x48, 0x89, 0xd0}); // rax = counter
            break;
        case S::literal:
            immediate(node.bits, right);
            break;
        default:
            if (slots[id] >= 5) {
                byte(right ? 0x4c : 0x48);
                byte(0x8b);
                modrm(right ? 3 : 0, scalar_home(unsigned(slots[id] - 5)));
            } else if (slots[id] >= 0) {
                byte(0x66);
                byte(right ? 0x49 : 0x48);
                emit({0x0f, 0x7e});
                byte((right ? 0xc3u : 0xc0u) | (unsigned(slots[id]) << 3));
            } else if (right)
                throw std::logic_error("unallocated right operand");
        }
    }
    void save(unsigned id) {
        if (slots[id] >= 5) {
            emit({0x48, 0x89});
            modrm(0, scalar_home(unsigned(slots[id] - 5)));
        } else if (slots[id] >= 0) {
            emit({0x66, 0x48, 0x0f, 0x6e});
            byte(0xc0u | (unsigned(slots[id]) << 3));
        }
    }
    void check(unsigned id, uint8_t condition) {
        failures.emplace_back(branch(condition), id);
    }
    uint8_t range_check(Scalar type) {
        switch (type) {
        case Scalar::i64:
            return 0x80; // JO
        case Scalar::u64:
            return 0x82; // JC
        case Scalar::i8:
            emit({0x4c, 0x0f, 0xbe, 0xd8});
            break;
        case Scalar::u8:
            emit({0x44, 0x0f, 0xb6, 0xd8});
            break;
        case Scalar::i16:
            emit({0x4c, 0x0f, 0xbf, 0xd8});
            break;
        case Scalar::u16:
            emit({0x44, 0x0f, 0xb7, 0xd8});
            break;
        case Scalar::i32:
            emit({0x4c, 0x63, 0xd8});
            break;
        case Scalar::u32:
            emit({0x41, 0x89, 0xc3});
            break;
        default:
            throw std::logic_error("invalid checked step");
        }
        emit({0x4c, 0x39, 0xd8}); // cmp rax, re-extended result
        return 0x85;
    }
    void overflow(unsigned id) {
        check(id, range_check(k.code[id].type));
    }
    static uint8_t condition(S op, Scalar t) {
        const bool sign = signed_scalar(t);
        switch (op) {
        case S::equal:
            return 0x84;
        case S::ne:
            return 0x85;
        case S::lt:
            return sign ? 0x8c : 0x82;
        case S::le:
            return sign ? 0x8e : 0x86;
        case S::gt:
            return sign ? 0x8f : 0x87;
        case S::ge:
            return sign ? 0x8d : 0x83;
        default:
            throw std::logic_error("invalid step predicate");
        }
    }
    void invert(Scalar t) {
        if (t == Scalar::flag) {
            emit({0x83, 0xf0, 1});
            return;
        }
        emit({0x48, 0xf7, 0xd0});
        if (t == Scalar::u8)
            emit({0x0f, 0xb6, 0xc0});
        if (t == Scalar::u16)
            emit({0x0f, 0xb7, 0xc0});
        if (t == Scalar::u32)
            emit({0x89, 0xc0});
    }
    void multiply(Scalar t) {
        if (t != Scalar::u64) {
            emit({0x49, 0x0f, 0xaf, 0xc3});
            return;
        }
        // MUL uses RDX for the high word. MOVQ preserves the carry flag.
        emit({0x66, 0x48, 0x0f, 0x6e, 0xea, 0x49, 0xf7, 0xe3, 0x66, 0x48, 0x0f, 0x7e, 0xea});
    }
    void expression(unsigned id) {
        const auto& step = k.code[id];
        load(step.a);
        if (ir::step_binary(step.op))
            load(step.b, true);
        switch (step.op) {
        case S::promote:
            break; // all scalar values are already extended
        case S::retype:
            retype(k.code[step.a].type, step.type);
            break;
        case S::mask:
            emit({0x48, 0xf7, 0xd8}); // negate a canonical 0/1
            if (!signed_scalar(step.type))
                retype(Scalar::i64, step.type);
            break;
        case S::invert:
            invert(step.type);
            break;
        case S::negate:
            emit({0x48, 0xf7, 0xd8});
            overflow(id);
            break;
        case S::add:
            emit({0x4c, 0x01, 0xd8});
            overflow(id);
            break;
        case S::sub:
            emit({0x4c, 0x29, 0xd8});
            overflow(id);
            break;
        case S::mul:
            multiply(step.type);
            overflow(id);
            break;
        case S::band:
            emit({0x4c, 0x21, 0xd8});
            break;
        case S::bor:
            emit({0x4c, 0x09, 0xd8});
            break;
        case S::bxor:
            emit({0x4c, 0x31, 0xd8});
            break;
        case S::minimum:
        case S::maximum:
            emit({0x4c, 0x39, 0xd8, 0x49, 0x0f});
            byte(condition(step.op == S::minimum ? S::gt : S::lt, step.type) - 0x40);
            byte(0xc3);
            break;
        default:
            emit({0x4c, 0x39, 0xd8, 0x0f});
            byte(condition(step.op, k.code[step.a].type) + 0x10);
            emit({0xc0, 0x0f, 0xb6, 0xc0}); // setcc al, movzx eax,al
        }
        save(id);
    }
    size_t unless(unsigned id) {
        const auto& test = k.code[id];
        if (ir::step_condition(test.op) && slots[id] < 0) {
            load(test.a);
            const auto& rhs = k.code[test.b];
            if (rhs.op == S::literal && rhs.bits <= INT32_MAX) {
                if (!rhs.bits)
                    emit({0x48, 0x85, 0xc0});
                else if (rhs.bits <= INT8_MAX) {
                    emit({0x48, 0x83, 0xf8});
                    byte(unsigned(rhs.bits));
                } else {
                    emit({0x48, 0x3d});
                    word(unsigned(rhs.bits));
                }
            } else {
                load(test.b, true);
                emit({0x4c, 0x39, 0xd8});
            }
            return branch(condition(test.op, k.code[test.a].type) ^ 1);
        }
        load(id);
        emit({0x85, 0xc0});
        return branch(0x84);
    }
    // CH carries the current row. The individual projections add to
    // slot * (the block's base-N value), which always fits in CL.
    void packed_steps(const detail::SymbolBlock& group) {
        const auto address = static_cast<uint8_t>(0x0b | (group.shift << 6)); // r11 + rcx*scale
        for (unsigned i = 0; i < group.chunk(); i += group.length) {
            for (unsigned j = 0; j < group.length; ++j) {
                emit({0x42, 0x0f, 0xb6, 0x44, 0x12});
                byte(i + j); // movzx eax,byte [rdx+r10+i+j]
                if (!j)
                    emit({0x45, 0x0f, 0xb6, 0x8c, 0x03}); // movzx r9d,byte [r11+rax+projection]
                else
                    emit({0x45, 0x02, 0x8c, 0x03}); // add r9b,[r11+rax+projection]
                word(group.projection(j));
            }
            emit({0x44, 0x88, 0xc9}); // mov cl,r9b
            if (!k.shape.scan) {
                emit({0x41, 0x0f, 0xb7, 0x8c, address});
                word(group.transitions()); // movzx ecx,word [r11+rcx*scale+table]
            } else if (group.length == 4) {
                emit({0x49, 0x8b, 0x8c, address});
                word(group.transitions());
                emit({0x43, 0x89, 0x4c, 0x10}); // store all four states
                byte(i);
                emit({0x48, 0xc1, 0xe9, 24}); // rcx = row:last
            } else {
                emit({0x41, 0x8b, 0x8c, address});
                word(group.transitions());
                emit({0x66, 0x43, 0x89, 0x4c, 0x10});
                byte(i);
                if (group.length == 3) {
                    emit({0xc1, 0xe9, 16, 0x43, 0x88, 0x4c, 0x10});
                    byte(i + 2); // exact final byte, never touch a fourth
                } else
                    emit({0xc1, 0xe9, 8});
            }
        }
    }

    // Test a block before changing the state or writing any prefix.
    // On a miss, advance a complete chunk before trying again.
    void finite_blocks(const std::vector<detail::StableInterval>& intervals,
                       const detail::SymbolBlock& group) {
        const auto chunk = static_cast<uint8_t>(group.chunk());
        vex = wide = !intervals.empty();
        auto splat = [&](unsigned b) {
            return Memory::constant(image.constant(obj::Bytes(32, static_cast<uint8_t>(b)), 32));
        };
        // Compute base-N digits independently of the preceding transition.
        // Keep the length in its incoming Win64 home slot while R9 is busy.
        if (group.classes)
            emit({0x4c, 0x89, 0x4c, 0x24, 32});
        auto top = bytes.size();
        if (group.classes)
            emit({0x48, 0x8b, 0x44, 0x24, 32});
        else
            emit({0x4c, 0x89, 0xc8});
        emit({0x4c, 0x29, 0xd0}); // rax = length - r10
        emit({0x48, 0x83, 0xf8, static_cast<uint8_t>(intervals.empty() ? chunk : 32)});
        auto tail = branch(0x82);
        std::vector<size_t> mixed;
        for (const auto& run : intervals) {
            emit({0x80, 0xfd, run.row}); // cmp ch,row
            auto next = branch(0x85);
            memop(0x6f, 2, 0, 0, Memory{2, 10, 0, 0, {}});
            if (run.ignore)
                memop(0xdb, 1, 0, 0, splat(255u ^ run.ignore)); // vpand
            // Translate [first,first+length) modulo 256 to a signed
            // interval starting at -128. A set sign bit in the compare
            // result marks an input outside the proved interval.
            memop(0xf8, 1, 0, 0, splat(run.first + 128));  // vpsubb
            memop(0x64, 1, 0, 0, splat(run.length + 127)); // vpcmpgtb
            prefix(1, 0);
            emit({0xd7, 0xc0, 0x85, 0xc0}); // vpmovmskb eax,ymm0; test eax,eax
            mixed.push_back(branch(0x85));
            byte(0xb9);
            word(unsigned(run.result) | (unsigned(run.row) << 8));
            if (k.shape.scan) {
                memop(0x6f, 2, 0, 0, splat(run.result));
                memop(0x7f, 2, 0, 0, Memory{8, 10, 0, 0, {}});
            }
            emit({0x49, 0x83, 0xc2, 32});
            resolve(branch(0), top);
            here(next);
        }
        for (auto jump : mixed)
            here(jump);
        const auto ordinary = bytes.size();
        if (group.classes)
            packed_steps(group);
        else {
            for (uint8_t i = 0; i < 8; ++i) {
                emit({0x42, 0x8a, 0x4c, 0x12, i});    // cl = input[r10+i]
                emit({0x41, 0x0f, 0xb7, 0x0c, 0x4b}); // ecx = table[rcx]
                if (k.shape.scan)
                    emit({0x43, 0x88, 0x4c, 0x10, i}); // output[r10+i] = cl
            }
        }
        emit({0x49, 0x83, 0xc2, chunk});
        resolve(branch(0), top);
        here(tail);
        if (!intervals.empty()) {
            if (group.classes) {
                // A short final block may still contain a complete group.
                emit({0x48, 0x83, 0xf8, chunk});
                resolve(branch(0x83), ordinary);
            }
            emit({0xc5, 0xf8, 0x77});
            vex = wide = false;
        }
        if (group.classes)
            emit({0x4c, 0x8b, 0x4c, 0x24, 32});
    }
    unsigned finite(Target target, unsigned& runs, detail::SymbolBlock& group) {
        auto machine = detail::state_table(k, target.l1_data_bytes);
        if (!machine)
            return 0;
        obj::Bytes start_rows, table;
        for (unsigned i = 0; i < 256; ++i)
            obj::put16(start_rows, uint16_t((machine->rows[i] << 8) | i));
        for (auto& row : machine->transitions)
            for (auto item : row)
                obj::put16(table, uint16_t((machine->rows[item] << 8) | item));
        // A word holds both the next row in its high byte and the
        // actual state in its low byte. Equal rows can share code and
        // storage without changing any prefix of a scan.
        emit({0x4c, 0x8d, 0x1d});
        ref(image.constant(start_rows, 64));
        emit({0x41, 0x0f, 0xb7, 0x0c, 0x4b}); // movzx ecx,word [r11+rcx*2]
        if (machine->stationary_seeds) {
            emit({0x81, 0xf9, 0x00, 0xff, 0, 0}); // cmp ecx,0xff00
            auto active = branch(0x82);
            if (k.shape.scan) {
                emit({0x4d, 0x85, 0xc9});
                auto empty = branch(0x84);
                auto loop = bytes.size();
                store();
                emit({0x49, 0xff, 0xc2, 0x4d, 0x39, 0xca});
                resolve(branch(0x82), loop);
                here(empty);
            } else
                store();
            emit({0x31, 0xc0, 0xc3});
            here(active);
        }
        group = detail::append_blocks(*machine, target.l1_data_bytes, k.shape.scan, table);
        emit({0x4c, 0x8d, 0x1d});
        ref(image.constant(table, 64));
        std::vector<detail::StableInterval> intervals;
        if (target.avx && target.avx2 && !target.scalar)
            intervals = detail::stable_intervals(*machine);
        runs = static_cast<unsigned>(intervals.size());
        if (runs || group.classes)
            finite_blocks(intervals, group);
        return unsigned(machine->transitions.size());
    }
    // For a unit change selected by a byte comparison the state is
    // monotone. Prove against the full remaining length before using
    // popcounts. If the bound fails, the checked scalar loop retains
    // the precise first overflowing element, including a partial tail.
    bool count(Target target) {
        if (k.shape.scan || k.shape.input != Scalar::u8 || scalar_width(k.shape.state) < 4 || !target.avx ||
            !target.avx2 || !target.popcnt || target.scalar)
            return false;
        const auto& c = k.code;
        if (c.size() != 9 || c[2].op != S::literal || !ir::step_condition(c[3].op) ||
            !((c[3].a == 1 && c[3].b == 2) || (c[3].a == 2 && c[3].b == 1)) || c[4].op != S::skip ||
            c[4].a != 3 || c[4].b != 8 || c[5].op != S::literal || c[5].bits != 1 ||
            (c[6].op != S::add && c[6].op != S::sub) ||
            !((c[6].a == 0 && c[6].b == 5) || (c[6].op == S::add && c[6].a == 5 && c[6].b == 0)) ||
            c[7].op != S::yield || c[7].a != 6 || c[8].op != S::yield || c[8].a != 0)
            return false;
        const bool sub = c[6].op == S::sub;
        emit({0x49, 0x83, 0xf9, 8});
        auto short_input = branch(0x82);
        emit({0x48, 0x89, 0xc8}); // rax = state
        emit({0x4c});
        byte(sub ? 0x29 : 0x01);
        byte(0xc8); // rax ±= length
        size_t retry;
        if (scalar_width(k.shape.state) == 8)
            retry = branch(signed_scalar(k.shape.state) ? 0x80 : 0x82);
        else {
            if (signed_scalar(k.shape.state))
                emit({0x4c, 0x63, 0xd8});
            else
                emit({0x41, 0x89, 0xc3});
            emit({0x4c, 0x39, 0xd8});
            retry = branch(0x85);
        }
        emit({0x4d, 0x89, 0xcb}); // r11 = remaining
        vex = wide = true;
        const auto test = c[3].op;
        const bool equal = test == S::equal || test == S::ne;
        const bool reverse = (test == S::lt || test == S::ge) != (c[3].a == 2);
        const bool invert_match = test == S::le || test == S::ge || test == S::ne;
        auto splat = [&](unsigned reg, unsigned b) {
            auto m = Memory::constant(image.constant(obj::Bytes(32, static_cast<uint8_t>(b)), 32));
            memop(0x6f, 2, reg, 0, m);
        };
        splat(1, unsigned(c[2].bits) ^ (equal ? 0u : 128u));
        if (!equal)
            splat(2, 128);
        auto accumulate = [&](unsigned offset, unsigned width) {
            Memory input{2, 10, 0, offset, {}};
            if (width == 8)
                memop(0x7e, 2, 0, 0, input); // vmovq, zero high lanes
            if (equal) {
                if (width == 8)
                    regop(0x74, 1, 0, 1, 0);
                else
                    memop(0x74, 1, 0, 1, input);
            } else {
                if (width == 8)
                    regop(0xef, 1, 0, 2, 0);
                else
                    memop(0xef, 1, 0, 2, input); // bias for unsigned comparison
                regop(0x64, 1, 0, reverse ? 1u : 0u, reverse ? 0u : 1u);
            }
            prefix(1, 0);
            emit({0xd7, 0xc0}); // vpmovmskb
            if (invert_match)
                emit({0xf7, 0xd0});
            if (width == 8)
                emit({0x0f, 0xb6, 0xc0}); // only the loaded bytes
            else if (width == 16 && invert_match)
                emit({0x0f, 0xb7, 0xc0});
            emit({0xf3, 0x0f, 0xb8, 0xc0}); // popcnt eax,eax
            byte(0x48);
            byte(sub ? 0x29 : 0x01);
            byte(0xc1);
        };
        for (auto block : {128u, 32u, 16u, 8u}) {
            wide = block >= 32;
            auto compare = [&] {
                if (block < 128) {
                    emit({0x49, 0x83, 0xfb});
                    byte(block);
                } else {
                    emit({0x49, 0x81, 0xfb});
                    word(block);
                }
            };
            compare();
            auto next = branch(0x82);
            auto top = bytes.size();
            for (unsigned offset = 0; offset < block; offset += 32)
                accumulate(offset, std::min(block, 32u));
            if (block < 128) {
                emit({0x49, 0x83, 0xc2});
                byte(block);
                if (block > 8) {
                    emit({0x49, 0x83, 0xeb});
                    byte(block);
                }
            } else {
                emit({0x49, 0x81, 0xc2});
                word(block);
                emit({0x49, 0x81, 0xeb});
                word(block);
            }
            if (wide) {
                compare();
                resolve(branch(0x83), top);
            }
            here(next);
        }
        emit({0xc5, 0xf8, 0x77});
        here(short_input);
        here(retry);
        return true;
    }
    template <class Yield> void steps(Yield selected) {
        size_t pending = 0;
        unsigned destination = 0;
        for (unsigned i = 2; i < k.code.size(); ++i) {
            if (i == destination)
                here(pending);
            const auto& s = k.code[i];
            if (s.op == S::literal || s.op == S::state || s.op == S::assign)
                continue;
            if (s.op == S::skip) {
                destination = s.b;
                pending = unless(s.a);
            } else if (s.op == S::yield) {
                selected(i);
            } else if (ir::step_condition(s.op) && slots[i] < 0 && k.code[i + 1].op == S::skip &&
                       k.code[i + 1].a == i) {
                // Consume the flags directly in the following guard.
            } else
                expression(i);
        }
    }
    void body() {
        std::vector<size_t> exits;
        steps([&](unsigned i) {
            const auto& s = k.code[i];
            if (k.shape.mapping())
                load(s.a);
            else if (s.a) {
                load(s.a);
                emit({0x48, 0x89, 0xc1}); // state = rax
            }
            if (i + 1 < k.code.size())
                exits.push_back(branch(0));
        });
        for (auto exit : exits)
            here(exit);
    }
    // For s ± n and s ± c every intermediate state is between the
    // endpoints. Compute the final endpoint first. If it is outside
    // the state type, leave RCX and RDX intact and run the checked
    // loop to identify the first failing step.
    bool series() {
        const auto id = k.code.back().a;
        const auto& op = k.code[id];
        if ((op.op != S::add && op.op != S::sub) || (op.a && (op.op != S::add || op.b)))
            return false;
        for (size_t i = 2; i + 1 < k.code.size(); ++i)
            if (i != id && k.code[i].op != S::literal && k.code[i].op != S::promote)
                return false;
        auto term = op.a ? op.a : op.b;
        while (k.code[term].op == S::promote)
            term = k.code[term].a;
        const auto& step = k.code[term];
        const bool varying = step.op == S::input;
        if (!varying &&
            (step.op != S::literal ||
             (signed_scalar(step.type) ? !std::in_range<int32_t>(std::bit_cast<int64_t>(step.bits))
                                       : step.bits > INT32_MAX)))
            return false;

        // Under the 32-bit bound the unsigned product n(n+1) fits
        // in 64 bits, and a signed 32-bit constant times n fits i64.
        size_t above32 = 0;
        if (scalar_width(k.shape.input) == 8) {
            emit({0x89, 0xd0, 0x48, 0x39, 0xd0}); // cmp zero-extended edx,rdx
            above32 = branch(0x85);
        }
        emit({0x48, 0x89, 0xd0, 0x4c, 0x29, 0xc8}); // rax = first - stop
        if (varying) {
            emit({0x4e, 0x8d, 0x5c, 0x0a, 1});                // r11 = first + stop + 1
            emit({0x49, 0x0f, 0xaf, 0xc3, 0x48, 0xd1, 0xe8}); // rax = rax*r11/2
        } else if (step.bits != 1) {
            emit({0x48, 0x69, 0xc0});
            word(static_cast<uint32_t>(step.bits));
        }
        emit({0x49, 0x89, 0xc3, 0x48, 0x89, 0xc8}); // r11 = delta, rax = seed
        if (op.op == S::add)
            emit({0x4c, 0x01, 0xd8});
        else
            emit({0x4c, 0x29, 0xd8});
        const auto replay = branch(range_check(op.type));
        emit({0x48, 0x89, 0xc1});
        store();
        emit({0x31, 0xc0, 0xc3});
        here(replay);
        if (above32)
            here(above32);
        return true;
    }
    void countdown(Report& report) {
        // The second argument is the initial counter. R9 is the
        // exclusive lower bound. Zero can never be a failing position.
        emit({0x4c, 0x39, 0xca}); // cmp rdx,r9
        auto empty = branch(0x86);
        const bool closed = series();
        const auto top = bytes.size();
        body();
        emit({0x48, 0xff, 0xca, 0x4c, 0x39, 0xca}); // dec rdx, cmp rdx,r9
        resolve(branch(0x85), top);
        here(empty);
        store();
        emit({0x31, 0xc0, 0xc3});
        for (auto [jump, step] : failures) {
            (void)step;
            here(jump);
        }
        if (!failures.empty()) {
            store();
            emit({0x48, 0x89, 0xd0, 0xc3}); // return counter
        }
        finish();
        report.details.push_back(k.symbol + "  register countdown  steps=" + std::to_string(k.code.size()) +
                                 " checks=" + std::to_string(failures.size()) +
                                 (closed ? "  monotone series" : ""));
    }
    void map_words(Target target, Report& report, size_t begin) {
        const auto packed = target.avx && target.avx2 && !target.scalar && vector_words(k, begin);
        if (packed)
            report.avx = report.avx2 = true;
        else
            emit({0x45, 0x31, 0xd2});
        emit({0x4d, 0x39, 0xca}); // cmp r10,r9
        auto empty = branch(0x84);
        const auto top = bytes.size();
        body();
        const auto width = word_width(k.shape.output);
        if (width == 2)
            byte(0x66);
        byte(width == 8 ? 0x4b : 0x43);
        byte(width == 1 ? 0x88 : 0x89);
        byte(0x04);
        byte((unsigned(std::countr_zero(width)) << 6) | 0x10); // [r8+r10*width],rax
        if (k.shape.state != Scalar::none) {
            stride(40, true);
            stride(48, false);
        } else {
            emit({0x48, 0x83, 0xc2});
            byte(word_width(k.shape.input));
        }
        emit({0x49, 0xff, 0xc2, 0x4d, 0x39, 0xca});
        resolve(branch(0x82), top);
        here(empty);
        emit({0x31, 0xc0});
        std::vector<size_t> exits;
        for (auto [jump, step] : failures) {
            exits.push_back(branch(0));
            here(jump);
            emit({0x4c, 0x89, 0xd0, 0x48, 0xc1, 0xe0, 16, 0x48, 0x0d});
            word(step + 1);
        }
        for (auto jump : exits)
            here(jump);
        end_words(k.symbol, begin);
        report.details.push_back(k.symbol + "  fixed-width map  steps=" + std::to_string(k.code.size()) +
                                 " checks=" + std::to_string(failures.size()) +
                                 (packed ? "  AVX2 lane masks" : "  scalar") +
                                 (zero_broadcast ? "  zero broadcast" : ""));
    }
    // RCX addresses current fields followed by pending fields. Each
    // slot is an extended machine word. Commit after the complete
    // return arm so a field may read any of its old neighbours.
    // The value of every checked expression is known before an arm
    // publishes its first field. Defer a store only if another field
    // in the same arm still reads the old value (including swaps).
    static constexpr unsigned dynamic_state = 256;
    unsigned publish(unsigned end, unsigned selector, unsigned current) {
        const auto count = unsigned(k.fields.size());
        unsigned pending = 0, next = dynamic_state;
        for (unsigned j = 0; j < count; ++j) {
            const auto arg = k.code[end - count + j].a;
            const auto& value = k.code[arg];
            const unsigned old = detail::record_states::node(j);
            if (j == selector) {
                if (value.op == S::literal)
                    next = unsigned(value.bits);
                else if (arg == old)
                    next = current;
            }
            const bool unchanged =
                arg == old || (j == selector && current != dynamic_state && next == current);
            if (unchanged && !k.shape.scan)
                continue;
            load(arg);
            if (!unchanged) {
                for (auto i = end - count + j + 1; i < end; ++i)
                    if (k.code[i].a == old)
                        pending |= 1u << j;
                emit({0x48, 0x89, 0x41});
                byte((j + ((pending >> j) & 1u) * max_state_fields) * 8);
            }
            if (k.shape.scan) {
                emit({0x4d, 0x8b, 0x58});
                byte(j * 8); // r11 = columns[j]
                const auto width = scalar_width(k.fields[j].type);
                if (width == 2)
                    byte(0x66);
                byte(width == 8 ? 0x4b : 0x43);
                byte(width == 1 ? 0x88 : 0x89);
                byte(0x04);
                byte((unsigned(std::countr_zero(width)) << 6) | 0x13);
            }
        }
        for (unsigned j = 0; j < count; ++j)
            if ((pending >> j) & 1u) {
                emit({0x48, 0x8b, 0x41});
                byte((j + max_state_fields) * 8);
                emit({0x48, 0x89, 0x41});
                byte(j * 8);
            }
        return next;
    }
    void record_loop(Report& report) {
        auto plan = detail::record_states::plan(k);
        std::array<size_t, dynamic_state + 1> entries{};
        std::vector<std::pair<size_t, unsigned>> edges;
        std::vector<size_t> done;
        emit({0x45, 0x31, 0xd2, 0x4d, 0x85, 0xc9});
        done.push_back(branch(0x84));
        // The arbitrary seed and computed states take the dispatch path.
        // A proven successor jumps straight to its specialized body.
        const auto dispatch = bytes.size();
        for (const auto& part : plan.cases) {
            emit({0x80, 0x79});
            byte(plan.field * 8);
            byte(part.value);
            edges.emplace_back(branch(0x84), part.value);
        }
        entries.fill(bytes.size());
        entries[dynamic_state] = dispatch;
        auto generate_case = [&](unsigned current) {
            steps([&](unsigned end) {
                auto next = publish(end, plan.field, current);
                emit({0x49, 0xff, 0xc2, 0x4d, 0x39, 0xca});
                done.push_back(branch(0x83));
                edges.emplace_back(branch(0), next);
            });
        };
        generate_case(dynamic_state);
        for (auto& part : plan.cases) {
            entries[part.value] = bytes.size();
            k = std::move(part.body);
            slots = k.temporaries();
            generate_case(part.value);
        }
        for (auto [jump, index] : edges)
            resolve(jump, entries[index]);
        for (auto exit : done)
            here(exit);
        emit({0x31, 0xc0, 0xc3});
        if (!failures.empty()) {
            for (auto& failure : failures)
                here(failure.first);
            emit({0x49, 0x8d, 0x42, 1, 0xc3}); // one-based failing index
        }
        finish();
        report.details.push_back(
            k.symbol + "  ordered record " + (k.shape.scan ? "scan" : "fold") +
            "  fields=" + std::to_string(k.fields.size()) + " checks=" + std::to_string(failures.size()) +
            (plan.cases.empty() ? "" : " specialized states=" + std::to_string(plan.cases.size())));
    }

  public:
    Recurrence(obj::Image& os, const ir::Recurrence& recurrence)
        : WordVectors(os), k(recurrence), slots(k.temporaries()) {}
    void generate(Target target, Report& report) {
        if (slots.empty())
            throw std::logic_error("invalid recurrence schedule");
        auto begin = start(k.symbol, k.visible);
        if (k.shape.mapping())
            return map_words(target, report, begin);
        if (k.record())
            return record_loop(report);
        read(k.shape.state, true, false);
        if (k.shape.countdown)
            return countdown(report);
        emit({0x45, 0x31, 0xd2}); // xor r10d,r10d
        unsigned runs = 0;
        detail::SymbolBlock group;
        const auto rows = finite(target, runs, group);
        if (runs)
            report.avx = report.avx2 = true;
        const bool packed = !rows && count(target);
        if (packed)
            report.avx = report.avx2 = report.popcnt = true;
        emit({0x4d, 0x39, 0xca}); // cmp r10,r9
        auto empty = branch(0x84);
        const auto top = bytes.size();
        if (rows) {
            emit({0x42, 0x8a, 0x0c, 0x12});       // mov cl,byte [rdx+r10]
            emit({0x41, 0x0f, 0xb7, 0x0c, 0x4b}); // movzx ecx,word [r11+rcx*2]
        } else
            body();
        if (k.shape.scan)
            store();
        emit({0x49, 0xff, 0xc2, 0x4d, 0x39, 0xca}); // inc r10, cmp r10,r9
        resolve(branch(0x82), top);
        here(empty);
        if (!k.shape.scan)
            store();
        emit({0x31, 0xc0, 0xc3});
        for (auto [jump, step] : failures) {
            here(jump);
            store(); // predecessor for diagnostic replay
            emit({0x4c, 0x89, 0xd0, 0x48, 0xc1, 0xe0, 16, 0x48, 0x0d});
            word(step + 1);
            byte(0xc3);
        }
        finish();
        report.details.push_back(k.symbol + "  ordered register " + (k.shape.scan ? "scan" : "fold") +
                                 "  steps=" + std::to_string(k.code.size()) +
                                 " checks=" + std::to_string(failures.size()) +
                                 (packed ? "  AVX2 count + POPCNT, checked scalar replay" : "") +
                                 (rows ? "  transition rows=" + std::to_string(rows) : "") +
                                 (group.classes ? (group.length == 4   ? "  quadruple byte classes="
                                                   : group.length == 3 ? "  triple byte classes="
                                                                       : "  paired byte classes=") +
                                                      std::to_string(group.classes)
                                                : "") +
                                 (runs ? "  AVX2 stable intervals=" + std::to_string(runs) : ""));
    }
};
} // namespace
void emit_recurrence(obj::Image& image, const ir::Recurrence& k, Target target, Report& report) {
    Recurrence(image, k).generate(target, report);
}
} // namespace hap::x64
