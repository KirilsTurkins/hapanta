#include "x64/encoder.hpp"

#include <bit>
#include <random>

// Record each target by instruction number, then decode the final bytes
// independently of the layout pass.
namespace {
using namespace hap;
void check(bool valid) {
    if (!valid)
        throw std::runtime_error("incorrect x64 branch layout");
}
struct Body : x64::Encoder {
    explicit Body(obj::Image& image) : Encoder(image) {}
    using Encoder::branch;
    using Encoder::byte;
    using Encoder::call;
    using Encoder::finish;
    using Encoder::here;
    using Encoder::resolve;
    using Encoder::start;
    size_t pos() const {
        return bytes.size();
    }
};

struct Decoded {
    size_t end, target;
};
Decoded read(const obj::Bytes& code, size_t at, unsigned condition) {
    int64_t delta = 0;
    if (code.at(at) == (condition ? condition - 0x10 : 0xeb)) {
        delta = std::bit_cast<int8_t>(code.at(at + 1));
        at += 2;
    } else {
        if (condition)
            check(code.at(at++) == 0x0f);
        check(code.at(at++) == (condition ? condition : 0xe9));
        uint32_t bits = 0;
        for (unsigned i = 0; i < 4; ++i)
            bits |= uint32_t(code.at(at++)) << (8 * i);
        delta = std::bit_cast<int32_t>(bits);
    }
    return {at, size_t(int64_t(at) + delta)};
}

void edge(uint8_t op, bool forward, size_t pad, bool short_form) {
    obj::Image image;
    Body body(image);
    size_t jump = forward ? body.branch(op) : 0;
    for (size_t i = 0; i < pad; ++i)
        body.byte(0x90);
    if (forward)
        body.here(jump);
    else
        body.resolve(body.branch(op), 0);
    body.finish();
    const auto& code = image[obj::Area::text].bytes;
    const auto branch = read(code, forward ? 0 : pad, op);
    check(branch.target == (forward ? code.size() : 0));
    check(branch.end == (forward ? 0 : pad) + (short_form ? 2 : op ? 6 : 5));
}

// Both displacements fit if both jumps are short. Holding either one
// at its full length prevents the other from shrinking.
void interlocked() {
    obj::Image image;
    Body body(image);
    const auto first = body.branch(0x84);
    for (unsigned i = 0; i < 124; ++i)
        body.byte(0x90);
    body.resolve(body.branch(0x85), 0);
    body.here(first);
    body.finish();
    const auto& code = image[obj::Area::text].bytes;
    check(body.pos() == 128);
    check(read(code, 0, 0x84).target == 128);
    check(read(code, 126, 0x85).target == 0);
}

// A single long edge requires each of its neighbours to grow, one by
// one. The length of a dependency chain is independent of branch reach.
void cascades() {
    constexpr size_t count = 257;
    obj::Image image;
    Body body(image);
    size_t handle = 0;
    for (size_t i = 0; i < count; ++i) {
        auto next = body.branch(0x81);
        if (handle)
            body.here(handle);
        handle = next;
        for (unsigned j = 0; j < (i + 1 == count ? 128u : 125u); ++j)
            body.byte(0x90);
    }
    body.here(handle);
    body.finish();
    const auto& code = image[obj::Area::text].bytes;
    for (size_t i = 0; i < count; ++i) {
        auto branch = read(code, i * 131, 0x81);
        check(branch.end == i * 131 + 6);
        check(branch.target == (i + 1 == count ? code.size() : (i + 1) * 131 + 6));
    }
    size_t start = body.pos();
    for (unsigned i = 0; i < 127; ++i)
        body.byte(0x90);
    for (size_t i = 0; i < count; ++i) {
        auto before = body.pos();
        body.resolve(body.branch(0x83), start);
        start = before;
        for (unsigned j = 0; j < 124; ++j)
            body.byte(0x90);
    }
    body.finish();
    check(body.pos() == count * 131 + 3 + 127 + count * 130);

    const auto begin = body.pos();
    std::vector<size_t> fallthrough;
    for (size_t i = 0; i < count; ++i)
        fallthrough.push_back(body.branch(i % 2 ? 0x86 : 0));
    for (auto h : fallthrough)
        body.here(h);
    body.call("callee");
    body.finish();
    check(body.pos() == begin + 5 && image[obj::Area::text].refs.back().offset == begin + 1);
}

// Enumerate every combination of short and long encodings for independent
// small programs. Each instruction is followed by at least one real byte.
void minimal() {
    constexpr unsigned count = 9;
    std::mt19937 rng(78513);
    for (unsigned trial = 0; trial < 320; ++trial) {
        obj::Image image;
        Body body(image);
        size_t pos[count + 1], handle[count];
        unsigned pad[count], dest[count];
        uint8_t op[count];
        for (unsigned i = 0; i < count; ++i) {
            pos[i] = body.pos();
            op[i] = rng() & 1 ? 0x85 : 0;
            handle[i] = body.branch(op[i]);
            dest[i] = rng() % (count + 1);
            pad[i] = 1 + rng() % 54;
            for (unsigned k = 0; k < pad[i]; ++k)
                body.byte(0x90);
        }
        pos[count] = body.pos();
        for (unsigned i = 0; i < count; ++i)
            body.resolve(handle[i], pos[dest[i]]);
        body.finish();
        size_t optimum = SIZE_MAX;
        for (unsigned mask = 0; mask < (1u << count); ++mask) {
            pos[0] = 0;
            for (unsigned i = 0; i < count; ++i)
                pos[i + 1] = pos[i] + pad[i] + ((mask >> i) & 1 ? 2 : op[i] ? 6 : 5);
            if (pos[count] >= optimum)
                continue;
            bool valid = true;
            for (unsigned i = 0; i < count; ++i)
                if ((mask >> i) & 1) {
                    const auto delta = int64_t(pos[dest[i]]) - int64_t(pos[i] + 2);
                    if (delta < -128 || delta > 127) {
                        valid = false;
                        break;
                    }
                }
            if (valid)
                optimum = pos[count];
        }
        check(body.pos() == optimum);
        pos[0] = 0;
        for (unsigned i = 0; i < count; ++i) {
            auto jump = read(image[obj::Area::text].bytes, pos[i], op[i]);
            pos[i + 1] = jump.end + pad[i];
            handle[i] = jump.target;
        }
        for (unsigned i = 0; i < count; ++i)
            check(handle[i] == pos[dest[i]]);
    }
}

// An ordinary instruction separates the two successors. A different
// edge may still enter the second jump with arbitrary flags.
void decisions() {
    for (unsigned cc = 0x80; cc <= 0x8f; ++cc) {
        for (auto second : {0u, cc ^ 1}) {
            for (auto gap : {1u, 127u, 128u}) {
                obj::Image image;
                Body body(image);
                auto a = body.branch(uint8_t(cc));
                auto b = body.branch(uint8_t(second));
                body.here(a);
                for (unsigned n = 0; n < gap; ++n)
                    body.byte(0x90);
                body.here(b);
                body.call("callee");
                body.finish();
                const auto& text = image[obj::Area::text];
                const auto result = read(text.bytes, 0, cc ^ 1);
                check(result.end == (gap <= 127 ? 2 : 6));
                check(result.target == result.end + gap);
                check(body.pos() == result.target + 5);
                check(text.refs.front().offset == result.target + 1);
            }
        }
        obj::Image image;
        Body body(image);
        auto alternate = body.branch(0x80);
        body.byte(0x90);
        const auto first = body.branch(uint8_t(cc));
        body.here(alternate);
        const auto second = body.branch(0);
        body.here(first);
        body.byte(0x90);
        body.here(second);
        body.finish();
        const auto& code = image[obj::Area::text].bytes;
        check(read(code, 0, 0x80).target == 5);
        check(read(code, 3, cc).target == 7);
        check(read(code, 5, 0).target == 8);
    }
}

// Model each of the 32 combinations of CF, PF, ZF, SF and OF. Follow
// both the original graph and the decoded bytes. Marker instructions
// are MOV AL,imm8, which leave every condition unchanged.
bool taken(unsigned op, unsigned flags) {
    if (!op)
        return true;
    const bool carry = flags & 1, parity = flags & 2, zero = flags & 4;
    const bool sign = flags & 8, overflow = flags & 16;
    const bool tests[]{
        overflow, carry, zero, carry || zero, sign, parity, sign != overflow, zero || (sign != overflow)};
    return tests[(op & 15) / 2] != bool(op & 1);
}
void paths() {
    std::mt19937 rng(54271);
    constexpr size_t count = 72;
    for (unsigned trial = 0; trial < 400; ++trial) {
        obj::Image image;
        Body body(image);
        size_t pos[count + 1], dest[count], handles[count];
        uint8_t op[count];
        for (size_t i = 0; i < count; ++i) {
            pos[i] = body.pos();
            auto choice = rng() % 6;
            op[i] = choice < 2 ? 0xb0 : choice == 2 ? 0 : uint8_t(0x80 + rng() % 16);
            if (op[i] == 0xb0) {
                body.byte(op[i]);
                body.byte(unsigned(i));
            } else {
                handles[i] = body.branch(op[i]);
                dest[i] = i + 1 + rng() % (count - i);
                if (choice == 5 && i + 2 <= count)
                    dest[i] = i + 2;
            }
        }
        pos[count] = body.pos();
        for (size_t i = 0; i < count; ++i)
            if (op[i] != 0xb0)
                body.resolve(handles[i], pos[dest[i]]);
        body.finish();
        const auto& code = image[obj::Area::text].bytes;
        for (unsigned flags = 0; flags < 32; ++flags) {
            std::vector<uint8_t> expected, actual;
            for (size_t i = 0; i < count;) {
                if (op[i] == 0xb0)
                    expected.push_back(uint8_t(i++));
                else
                    i = taken(op[i], flags) ? dest[i] : i + 1;
            }
            for (size_t i = 0; i < code.size();) {
                auto first = code.at(i);
                if (first == 0xb0) {
                    actual.push_back(code.at(i + 1));
                    i += 2;
                } else {
                    unsigned cc = first == 0x0f ? code.at(i + 1) : (first & 0xf0) == 0x70 ? first + 0x10 : 0;
                    auto edge = read(code, i, cc);
                    check(edge.target >= edge.end && edge.target <= code.size());
                    i = taken(cc, flags) ? edge.target : edge.end;
                }
            }
            check(actual == expected);
        }
    }
}

void crossed() {
    obj::Image image;
    Body body(image);
    std::mt19937 rng(62781);
    constexpr size_t count = 80;
    size_t reloc = 0;
    for (unsigned n = 0; n < 128; ++n) {
        size_t begin[count], handles[count], targets[count];
        uint8_t conditions[count];
        const auto start = body.start("fn" + std::to_string(n));
        for (size_t i = 0; i < count; ++i) {
            begin[i] = body.pos();
            body.byte(0x90);
            conditions[i] = i % 17 ? uint8_t(0x80 + rng() % 16) : 0;
            handles[i] = body.branch(conditions[i]);
            body.call("callee");
        }
        for (size_t i = 0; i < count; ++i) {
            targets[i] = rng() % count;
            body.resolve(handles[i], begin[targets[i]]);
        }
        body.finish();
        const auto& section = image[obj::Area::text];
        size_t pos = start;
        for (size_t i = 0; i < count; ++i) {
            begin[i] = pos;
            check(section.bytes.at(pos++) == 0x90);
            const auto next = read(section.bytes, pos, conditions[i]);
            handles[i] = next.target;
            check(section.bytes.at(next.end) == 0xe8);
            check(section.refs.at(reloc++).offset == next.end + 1);
            pos = next.end + 5;
        }
        for (size_t i = 0; i < count; ++i)
            check(handles[i] == begin[targets[i]]);
        check(pos == body.pos());
    }
}
} // namespace
void branch_layout() {
    // JMP followed by every Jcc condition code.
    for (unsigned op = 0; op <= 16; ++op) {
        const auto jump = uint8_t(op ? 0x7f + op : 0);
        edge(jump, true, 127, true);
        edge(jump, true, 128, false);
        edge(jump, false, 126, true);
        edge(jump, false, 127, false);
    }
    interlocked();
    cascades();
    minimal();
    decisions();
    paths();
    crossed();
    obj::Image image;
    Body body(image);
    // Deleting the jump to fallthrough makes the outer span fit rel8.
    const auto outer = body.branch(0x85);
    for (unsigned i = 0; i < 127; ++i)
        body.byte(0x90);
    body.here(body.branch(0));
    body.here(outer);
    body.finish();
    check(body.pos() == 129 && read(image[obj::Area::text].bytes, 0, 0x85).target == 129);

    auto reject = [](auto invalid) {
        obj::Image test;
        Body code(test);
        try {
            invalid(code);
            code.finish();
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid branch layout accepted");
    };
    reject([](Body& b) { b.branch(0); });
    reject([](Body& b) { b.branch(1); });
    reject([](Body& b) { b.resolve(b.branch(0), 3); });
    reject([](Body& b) { b.resolve(b.branch(0), 6); });
    reject([](Body& b) {
        auto first = b.branch(0);
        b.resolve(b.branch(0), 6);
        b.here(first);
    });
    reject([](Body& b) {
        auto j = b.branch(0);
        b.here(j);
        b.here(j);
    });
}
