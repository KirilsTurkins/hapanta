#include "x64/value_access.hpp"
#include "x64/value_digits.hpp"
#include "common/value_node.hpp"
#include "common/byte_query.hpp"
#include <bit>

namespace hap::x64::value_code {
using namespace rt::transient;

// Specialize a private radix reduction for its constant multiplier
// and offset. The length proof covers every prefix, so the loop only
// needs to check digit validity. RCX and RDX survive every miss.
void Access::digits(const Step& step) {
    if (step.guarded.kind == Guarded::checked_digits) {
        // Bit one distinguishes a compact integer from both flags.
        // On a flag, the predicate helper ran. Restore the original
        // offset in RDX before calling the decoder. MOV preserves ZF.
        static_assert((number_tag & 2) && !(no & 2) && !(yes & 2));
        emit({0x48, 0x89, 0xd0, 0xf6, 0xc2, 2, 0xba});
        word(static_cast<uint32_t>(step.literal));
        const auto flag = branch(0x84);
        slow.push_back({&step, {flag}, bytes.size()});
        return;
    }
    const bool query = step.guarded.kind == Guarded::digit_query;
    const auto base = query ? 1u + step.guarded.operand : static_cast<unsigned>(step.args[2].bits);
    const auto offset = query ? step.guarded.tag : static_cast<unsigned>(step.args[1].bits >> 3);
    const auto limit = digit_limit(base, offset);
    static_assert(sizeof(Node) == 16 && object_tag == 1 && offsetof(Node, layout) == 0);

    // A byte query takes its data in RDX. A standalone reduction
    // receives the same data in RCX. Neither guard changes its inputs.
    const auto source = static_cast<uint8_t>(query ? 2 : 1);
    auto address = [source](unsigned code) { return static_cast<uint8_t>(code | source); };
    std::vector<size_t> misses;
    if (step.guarded.view == Guarded::View::byte_span) {
        // Successful byte_span admits exactly a byte object or a
        // handle. All handles (including bindings) have a clear low bit.
        static_assert(object_tag == 1 && !(wildcard & 1));
        emit({0xf6, address(0xc0), 1}); // test dl/cl,1
        misses.push_back(branch(0x84));
    } else if (step.guarded.view != Guarded::View::bytes) {
        emit({0x89, static_cast<uint8_t>(0xc0 | (source << 3)), 0x24, mask, 0x3c, object_tag});
        misses.push_back(branch(0x85));
        emit({0x66, 0x83, address(0x78), 0xff, static_cast<uint8_t>(Layout::bytes)});
        misses.push_back(branch(0x85));
    }
    emit({0x44, 0x8b, address(0x58), offsetof(Node, size) - object_tag}); // r11d = n
    // A query must preserve the identity of an empty reduction.
    // Test 1..limit with one unsigned comparison in that case.
    if (query)
        emit({0x41, 0x8d, 0x43, 0xff, 0x83, 0xf8, static_cast<uint8_t>(limit - 1)});
    else
        emit({0x41, 0x83, 0xfb, static_cast<uint8_t>(limit)});
    const auto excessive = branch(0x87);
    if (limit == 32)
        misses.push_back(excessive);
    emit({0x31, 0xc0});
    size_t empty = 0;
    if (!query) {
        emit({0x45, 0x85, 0xdb});
        empty = branch(0x84);
    }
    digit_payload(query);

    const auto loop = bytes.size();
    emit({0x45, 0x0f, 0xb6, 0x02}); // movzx r8d,byte [r10]
    auto immediate = [&](uint8_t modrm, unsigned value) {
        if (value <= 127)
            emit({0x41, 0x83, modrm, static_cast<uint8_t>(value)});
        else {
            emit({0x41, 0x81, modrm});
            word(value);
        }
    };
    if (offset)
        immediate(0xe8, offset); // sub r8d,offset
    size_t invalid = 0;
    if (base < 256 - offset) {
        immediate(0xf8, base); // cmp r8d,base, including wrapped underflow
        invalid = branch(0x83);
    } else if (offset)
        invalid = branch(0x82); // only an offset underflow can fail
    if (invalid && !query)
        misses.push_back(invalid);
    if (limit < 32 || (invalid && query))
        digit_edges.push_back({slow.size(), limit < 32 ? excessive : 0, query ? invalid : 0, loop, limit,
                               static_cast<uint8_t>(offset)});

    if (base == 10 || base == 2 || base == 4 || base == 8) {
        if (base == 10)
            emit({0x48, 0x8d, 0x04, 0x80}); // 5*rax
        const auto scale = base == 10 ? 1 : std::countr_zero(base);
        emit({0x49, 0x8d, 0x04, static_cast<uint8_t>(scale << 6)}); // r8 + scale*rax
    } else {
        if (std::has_single_bit(base))
            emit({0x48, 0xc1, 0xe0, static_cast<uint8_t>(std::countr_zero(base))});
        else if (base <= 127)
            emit({0x48, 0x6b, 0xc0, static_cast<uint8_t>(base)});
        else {
            emit({0x48, 0x69, 0xc0});
            word(base);
        }
        emit({0x4c, 0x01, 0xc0}); // add rax,r8
    }
    emit({0x49, 0xff, 0xc2, 0x4d, 0x39, 0xda}); // ++r10, cmp r10,r11
    resolve(branch(0x85), loop);
    if (empty)
        here(empty);
    emit({0x48, 0x8d, 0x04, 0xc5});
    word(number_tag);
    slow.push_back({&step, std::move(misses), bytes.size()});
}

void Access::digit_payload(bool query) {
    const auto source = static_cast<uint8_t>(query ? 2 : 1);
    auto address = [source](unsigned code) { return static_cast<uint8_t>(code | source); };
    emit({0x4c, 0x8b, address(0x50), offsetof(Node, data) - object_tag}); // r10 = data
    emit({0x4c, 0x8d, address(0x40), sizeof(Node) - object_tag});         // r8 = inline payload
    emit({0x4d, 0x85, 0xd2, 0x4d, 0x0f, 0x44, 0xd0});                     // cmovz r10,r8
    emit({0x4d, 0x01, 0xd3});                                             // r11 = end
}

// Only long input and a proven rejecting digit reach these blocks.
// No decision in the short success path has to skip their code.
void Access::finish_digits() {
    for (const auto& edge : digit_edges) {
        auto& miss = slow.at(edge.path);
        const auto& step = *miss.step;
        if (edge.invalid) {
            // The complete predicate truth table was checked at compile
            // time. One bad byte decides both any-invalid and all-valid.
            const auto use = ByteQuery::read(step.args[4].bits).use;
            here(edge.invalid);
            byte(0xb8);
            word(static_cast<uint32_t>(truth_word(use == ByteUse::any)));
            resolve(branch(0), miss.resume);
        }
        if (!edge.padded)
            continue;
        here(edge.padded);
        const bool query = step.guarded.kind == Guarded::digit_query;
        if (query)
            emit({0x83, 0xf8, 31}); // n-1 excludes the empty query
        else
            emit({0x41, 0x83, 0xfb, 32});
        miss.branches.push_back(branch(0x87));
        // A zero prefix leaves the initial accumulator at zero. Validate
        // all excess bytes against the origin, then use the same bounded
        // loop on the suffix. A nonzero prefix needs the full decoder.
        digit_payload(query);
        emit({0x4d, 0x8d, 0x43, static_cast<uint8_t>(0u - edge.limit)}); // r8 = end-limit
        const auto test = bytes.size();
        emit({0x41, 0x80, 0x3a, edge.offset}); // cmp byte ptr [r10],offset
        miss.branches.push_back(branch(0x85));
        emit({0x49, 0xff, 0xc2, 0x4d, 0x39, 0xc2}); // ++r10, cmp r10,r8
        resolve(branch(0x85), test);
        emit({0x31, 0xc0});
        resolve(branch(0), edge.loop);
    }
}
} // namespace hap::x64::value_code
