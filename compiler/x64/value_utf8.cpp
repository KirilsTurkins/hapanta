#include "x64/value_utf8.hpp"
#include "x64/integer_code.hpp"
#include "common/byte_text.hpp"
#include "common/byte_window.hpp"

#include <array>

namespace hap::x64::value_code {
namespace {
constexpr auto utf8_prefix_symbol = "$utf8_prefix";

// Each bit describes one forbidden set of (lead, second) pairs.
// The first two sets reject the lead regardless of the following
// byte. The continuation mask checks all other length constraints.
struct Restrictions {
    using Nibbles = std::array<uint8_t, 16>;
    Nibbles high{}, low{}, next{};

    constexpr Restrictions() {
        enum : uint8_t { short_lead = 1, long_lead = 2, e0 = 4, ed = 8, f0 = 16, f4 = 32 };
        high[12] = short_lead;
        high[14] = e0 | ed;
        high[15] = long_lead | f0 | f4;
        low[0] = short_lead | e0 | f0;
        low[1] = short_lead;
        low[4] = f4;
        for (unsigned i = 5; i < low.size(); ++i)
            low[i] = long_lead;
        low[13] |= ed;
        next.fill(short_lead | long_lead);
        next[8] |= e0 | f0;
        next[9] |= e0 | f4;
        next[10] |= ed | f4;
        next[11] |= ed | f4;
    }
};

// Win64 leaf (address, length) -> number of complete, valid input
// bytes. Return at a known scalar boundary, including on failure. The
// caller decodes the remainder to recover the exact first bad offset.
class Utf8 final : public IntegerCode {
    Memory nibbles;
    Memory table(const Restrictions::Nibbles& data) {
        obj::Bytes lanes(32);
        for (unsigned i = 0; i < 32; ++i)
            lanes[i] = data[i & 15];
        return Memory::constant(image.constant(lanes, 32));
    }
    void lookup(unsigned dst, unsigned key, const Memory& data) {
        memop(0x6f, 2, dst, 0, data);
        prefix(1, dst, nullptr, 2, false, dst, key);
        byte(0x00); // vpshufb, identical table in both halves
        byte(0xc0 | (dst << 3) | key);
    }
    void high(unsigned dst, unsigned src) {
        prefix(1, dst);
        emit({0x71, static_cast<uint8_t>(0xd0 | src), 4}); // vpsrlw
        memop(0xdb, 1, dst, dst, nibbles);
    }
    void restrict_pairs() {
        constexpr Restrictions bad;
        high(1, 0);
        lookup(4, 1, table(bad.high));
        memop(0xdb, 1, 2, 0, nibbles);
        lookup(5, 2, table(bad.low));
        regop(0xdb, 1, 4, 4, 5);
        // The loop requires one additional input byte. This unaligned
        // read covers pairs spanning both a lane and a block boundary.
        memop(0x6f, 2, 3, 0, {cx, ax, 0, 1, {}});
        high(3, 3);
        lookup(5, 3, table(bad.next));
        prefix(1, 0, nullptr, 2, false, 4, 5);
        emit({0x17, 0xe5}); // vptest ymm4,ymm5
    }
    void leading(Reg dst, Reg previous) {
        regop(0xfc, 1, 0, 0, 0); // vpaddb, shift each byte by one
        regop(0xd7, 1, dst, 0, 0);
        rr(0x21, dst, previous, false);
    }

  public:
    explicit Utf8(obj::Image& out) : IntegerCode(out) {}
    void generate() {
        start(utf8_prefix_symbol);
        wide = vex = true;
        nibbles = Memory::constant(image.constant(obj::Bytes(32, 15), 32));
        zero(ax);
        const auto check = bytes.size();
        cmp(dx, 33);
        auto tail = branch(0x82);
        memop(0x6f, 2, 0, 0, {cx, ax, 0, 0, {}});
        regop(0xd7, 1, r8, 0, 0); // high bits
        rr(0x85, r8, r8, false);
        auto ascii = branch(0x84);
        restrict_pairs();
        auto invalid = branch(0x85);

        // A byte leading with 11, 111 or 1111 requires a continuation
        // one, two or three positions later respectively. A continuation
        // itself starts with 10. Compare all 32 positions at once.
        leading(r9, r8);
        leading(r10, r9);
        leading(r11, r10);
        rr(0x31, r8, r9, false);
        shift(r10, 4, 2);
        shift(r11, 4, 3);
        rr(0x09, r10, r11);
        lea(r11, r9, 0, r9);
        rr(0x09, r10, r11);
        rr(0x39, r8, r10, false);
        auto mismatch = branch(0x85);
        shift(r10, 5, 32);
        auto incomplete = branch(0x85);
        here(ascii);
        add(ax, 32);
        sub(dx, 32);
        resolve(branch(0), check);

        // Pending continuation bits imply a final lead in lanes 29..31.
        // Leave the entire scalar to the next block or the decoder.
        here(incomplete);
        emit({0x45, 0x0f, 0xbd, 0xc9}); // bsr r9d,r9d
        rr(0x01, ax, r9);
        rr(0x29, dx, r9);
        resolve(branch(0), check);
        here(tail);
        here(invalid);
        here(mismatch);
        clear_high();
        byte(0xc3);
        finish();
    }
};
} // namespace

unsigned bind_utf8(Steps& steps, Target target) {
    const bool native = target.avx && target.avx2 && !target.scalar;
    unsigned count = 0;
    for (auto& step : steps) {
        if (step.mode != Step::Mode::invoke)
            continue;
        unsigned index;
        bool required = true;
        if (step.helper == "hp_local_decode" || step.helper == "hp_local_split_text" ||
            step.helper == "hp_local_split_ascii" || step.helper == "hp_local_split_count")
            index = 2;
        else if (step.helper == "hp_local_utf8" || step.helper == "hp_local_utf8_test" ||
                 step.helper == "hp_local_split_item" || step.helper == "hp_local_replace_text" ||
                 step.helper == "hp_local_split_empty")
            index = 4;
        else if (step.helper == "hp_local_byte_select_text")
            index = 5;
        else if (step.helper == "hp_local_window") {
            index = 5;
            const auto view = ByteWindow::read(step.args[4].bits);
            required = view.to_text && !view.from_text;
        } else if (step.helper == "hp_local_mapped_text") {
            index = 5;
            required = !ByteText::read(step.args[4].bits).valid;
        } else
            continue;
        if (native && required) {
            step.args[index] = ir::Arg::addr(utf8_prefix_symbol);
            ++count;
        } else
            step.args[index] = ir::Arg::imm(0);
    }
    return count;
}

void emit_utf8(obj::Image& image, Report& report) {
    Utf8(image).generate();
    report.avx = report.avx2 = true;
}
} // namespace hap::x64::value_code
