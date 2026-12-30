#include "ir/order.hpp"
#include "x64/generate.hpp"
#include "x64/integer_code.hpp"
#include <cstddef>

namespace hap::x64 {
namespace {
// Win64 leaf. RCX visits signed keys, RDX counts them, R8 supplies
// private scratch, R9 points at the range proof and optional probes.
class OrderCode final : public IntegerCode {
    using enum OrderQuery;
    static constexpr int32_t bias = offsetof(OrderFrame, bias), range = offsetof(OrderFrame, range);
    const ir::Order& plan;
    bool simd;
    std::vector<size_t> rejected, done;

    void next_key(size_t head, Reg keys = cx) {
        add(keys, 4);
        sub(dx, 1);
        resolve(branch(0x85), head);
    }
    void normalized(Reg dst, Reg keys) {
        load32(dst, keys);
        operand(0x2b, dst, r9, bias);
    }
    void negate(Reg r) {
        rex(true, 0, r);
        byte(0xf7);
        byte(0xd8 + (r & 7));
    }
    void table_size(unsigned n) {
        rex(false, 0, r9);
        byte(0x81);
        address(7, r9, range);
        word(n);
    }
    void compact_key(Reg dst, Reg keys = cx) {
        normalized(dst, keys);
        if (plan.reverse)
            arithmetic(6, dst, 255);
    }

    // Only the least ending key at each length can matter to an
    // extension. Those tails strictly increase. In a bounded domain
    // they form a bit set. Inserting a key replaces its successor,
    // with an unsigned borrow carrying into the next word.
    void tails() {
        table_size(0);
        auto large = branch(0x84);
        mov(di, cx);
        auto head = bytes.size();
        compact_key(cx, di);
        mov(si, cx);
        shift(si, 5, 6);
        imm(r10, 1);
        emit({0x49, 0xd3, 0xe2}); // shl r10,cl
        load(r11, r8, 0, si, 3);
        mov(bx, r11);
        rr(0x29, bx, r10);
        rr(0x19, cx, cx, false);
        rr(0x21, r11, bx);
        rr(0x09, r11, r10);
        store(r11, r8, 0, si, 3);
        rr(0x85, cx, cx, false);
        auto already = branch(0x84);
        auto carry_word = bytes.size();
        add(si, 1);
        cmp(si, 4);
        auto extend = branch(0x84);
        load(r11, r8, 0, si, 3);
        rr(0x85, r11, r11);
        resolve(branch(0x84), carry_word);
        lea(bx, r11, -1);
        rr(0x21, bx, r11);
        store(bx, r8, 0, si, 3);
        auto replaced = branch(0);
        here(extend);
        add(ax, 1);
        here(already);
        here(replaced);
        next_key(head, di);
        done.push_back(branch(0));

        // Unbounded signed keys use a binary search in the same list
        // of minimal tails, O(n log L) for an answer of length L.
        here(large);
        head = bytes.size();
        load32(r10, cx);
        zero(si);
        mov(di, ax);
        auto search = bytes.size();
        rr(0x39, si, di);
        auto place = branch(0x83);
        lea(bx, si, 0, di);
        shift(bx, 5, 1);
        operand(0x3b, r10, r8, 0, bx, 2);
        auto after = branch(plan.reverse ? 0x8c : 0x8f);
        mov(di, bx);
        resolve(branch(0), search);
        here(after);
        lea(si, bx, 1);
        resolve(branch(0), search);
        here(place);
        store32(r10, r8, 0, si, 2);
        rr(0x39, si, ax);
        auto keep = branch(0x85);
        add(ax, 1);
        here(keep);
        next_key(head);
    }
    void read_counter(Reg index, int32_t offset) {
        rex(false, bx, r8, index);
        emit({0x0f, 0xb7});
        address(bx, r8, offset, index, 1);
        rr(0x01, ax, bx, false);
    }
    // A compact rank has two digits. One prefix vector counts all
    // larger high digits. The other counts larger low digits within
    // the same high digit. Each update adds a prefix of ones.
    void compact_pairs() {
        obj::Bytes data(64);
        std::fill_n(data.begin(), 32, uint8_t(255));
        emit({0x48, 0x8d, 0x3d});
        ref(image.constant(data, 32));
        add(di, 32);
        regop(0xef, 1, 0, 0, 0);
        const auto head = bytes.size();
        compact_key(r10);
        mov(si, r10);
        shift(si, 5, 4);
        read_counter(si, 0);
        read_counter(r10, 32);
        mov(r11, r10);
        arithmetic(4, r11, 15);
        arithmetic(4, r10, -16);
        negate(si);
        negate(r11);
        Memory row{r8, r10, 1, 32, {}};
        memop(0xf9, 1, 0, 0, Memory{di, si, 1, 0, {}});
        Pack::store(0, Memory{r8, -1, 0, 0, {}});
        Pack::load(1, row);
        memop(0xf9, 1, 1, 1, Memory{di, r11, 1, 0, {}});
        Pack::store(1, row);
        next_key(head);
        done.push_back(branch(0));
    }
    void ranks() {
        if (simd) {
            table_size(256);
            auto long_keys = branch(0x87);
            cmp(dx, 65535);
            auto long_input = branch(0x87);
            compact_pairs();
            here(long_keys);
            here(long_input);
        }
        // A Fenwick tree stores counts in power-of-two intervals.
        // Query the strict prefix, then add this position to the tree.
        load32(di, r9, range);
        auto head = bytes.size();
        normalized(r10, cx);
        if (plan.reverse)
            add(r10, 1);
        else {
            mov(si, di);
            rr(0x29, si, r10);
            mov(r10, si);
        }
        lea(si, r10, -1);
        rr(0x85, si, si);
        auto skip = branch(0x84);
        auto collect = bytes.size();
        load32(bx, r8, 0, si, 2);
        rr(0x01, ax, bx);
        lea(bx, si, -1);
        rr(0x21, si, bx);
        resolve(branch(0x85), collect);
        here(skip);
        auto update = bytes.size();
        rex(false, 0, r8, r10);
        byte(0xff);
        address(0, r8, 0, r10, 2);
        mov(si, r10);
        negate(si);
        rr(0x21, si, r10);
        rr(0x01, r10, si);
        rr(0x39, r10, di);
        resolve(branch(0x86), update);
        next_key(head);
    }

    void mark(int32_t offset) {
        load32(r10, cx, offset);
        rr(0x29, r10, di, false);
        rr(0x09, ax, r10, false);
        arithmetic(4, r10, 8191);
        rex(false, 0, r8, r10);
        byte(0xc6);
        address(0, r8, 0, r10);
        byte(1);
    }
    void distinct_count() {
        load32(di, r9, bias);
        cmp(dx, 4);
        auto rest = branch(0x82);
        auto block = bytes.size();
        for (int i = 0; i < 4; i++)
            mark(i * 4);
        add(cx, 16);
        sub(dx, 4);
        cmp(dx, 4);
        resolve(branch(0x83), block);
        here(rest);
        rr(0x85, dx, dx);
        auto none_left = branch(0x84);
        auto last = bytes.size();
        mark(0);
        next_key(last);
        here(none_left);
        cmp(ax, 8192);
        rejected.push_back(branch(0x83));
        zero(ax);
        imm(dx, 8192);
        if (simd) {
            regop(0xef, 1, 0, 0, 0);
            regop(0xef, 1, 1, 1, 1);
            auto sum = bytes.size();
            memop(0xf6, 1, 2, 0, Memory{r8, -1, 0, 0, {}}); // vpsadbw
            regop(0xd4, 1, 1, 1, 2);
            add(r8, 32);
            sub(dx, 32);
            resolve(branch(0x85), sum);
            instruction(3, 0x19, false, 1, 0, 2);
            byte(1);
            wide = false;
            regop(0xd4, 1, 1, 1, 2);
            regop(0x73, 1, 3, 2, 1);
            byte(8);
            regop(0xd4, 1, 1, 1, 2);
            emit({0xc5, 0xf9, 0x7e, 0xc8});
        } else {
            auto sum = bytes.size();
            emit({0x41, 0x0f, 0xb6, 0x18});
            rr(0x01, ax, bx);
            add(r8, 1);
            sub(dx, 1);
            resolve(branch(0x85), sum);
        }
    }

    void probes() {
        load(r10, r9, offsetof(OrderFrame, probes));
        load(r11, r9, offsetof(OrderFrame, count));
    }
    void next_probe(size_t head) {
        add(r10, 4);
        sub(r11, 1);
        resolve(branch(0x85), head);
    }
    void first_positions() {
        probes();
        const auto outer = bytes.size();
        load32(bx, r10);
        zero(si);
        mov(di, dx);
        if (simd) {
            // Search independent packs but return the earliest match.
            // No search index or padded read is needed, even for misses.
            replicate(0, Memory{r10, -1, 0, 0, {}});
            cmp(di, 32);
            auto short_input = branch(0x82);
            auto scan = bytes.size();
            for (unsigned k = 0; k < 4; ++k)
                memop(0x76, 1, k + 1, 0, Memory{cx, si, 2, k * 32, {}});
            regop(0xeb, 1, 1, 1, 2);
            regop(0xeb, 1, 3, 3, 4);
            regop(0xeb, 1, 1, 1, 3);
            instruction(2, 0x17, false, 1, 0, 1); // vptest
            auto match = branch(0x85);
            add(si, 32);
            sub(di, 32);
            cmp(di, 32);
            resolve(branch(0x83), scan);
            here(short_input);
            here(match);
        }
        rr(0x85, di, di);
        auto miss = branch(0x84);
        auto tail = bytes.size();
        operand(0x3b, bx, cx, 0, si, 2);
        auto hit = branch(0x84);
        add(si, 1);
        sub(di, 1);
        resolve(branch(0x85), tail);
        here(miss);
        here(hit);
        rr(0x01, ax, si);
        next_probe(outer);
    }
    void insertion_sum() {
        load32(di, r9, range);
        load32(r11, r9, bias);
        mov(si, dx);
        zero(bx);
        auto build = bytes.size();
        load32(r10, cx);
        rr(0x29, r10, r11, false);
        rr(0x39, r10, di, false);
        rejected.push_back(branch(0x83));
        rr(0x39, r10, bx, false);
        rejected.push_back(branch(0x82));
        mov(bx, r10);
        rex(false, 0, r8, r10);
        byte(0xff);
        address(0, r8, 4, r10, 2);
        next_key(build);
        zero(dx);
        zero(bx);
        auto sum = bytes.size();
        operand(0x03, bx, r8, 4, dx, 2);
        store32(bx, r8, 4, dx, 2);
        add(dx, 1);
        rr(0x39, dx, di);
        resolve(branch(0x82), sum);
        probes();
        auto lookup = bytes.size();
        normalized(bx, r10);
        rr(0x39, bx, di, false);
        auto outside = branch(0x83);
        load32(bx, r8, 0, bx, 2);
        rr(0x01, ax, bx);
        auto inside = branch(0);
        here(outside);
        load32(bx, r10);
        operand(0x3b, bx, r9, bias);
        auto below = branch(0x8c);
        rr(0x01, ax, si);
        here(below);
        here(inside);
        next_probe(lookup);
    }

  public:
    OrderCode(obj::Image& os, const ir::Order& p, Target t)
        : IntegerCode(os), plan(p),
          simd(t.avx2 && !t.scalar && (p.kind == distinct || p.kind == first || p.kind == discordance)) {}
    void write(const std::string& label, Report& report) {
        enter(label, {bx, si, di});
        wide = vex = simd;
        zero(ax);
        switch (plan.kind) {
        case discordance:
            ranks();
            break;
        case rising:
            tails();
            break;
        case distinct:
            distinct_count();
            break;
        case first:
            first_positions();
            break;
        case boundaries:
            insertion_sum();
            break;
        }
        if (!rejected.empty()) {
            done.push_back(branch(0));
            for (auto j : rejected)
                here(j);
            imm(ax, UINT64_MAX);
        }
        for (auto j : done)
            here(j);
        if (simd)
            report.avx = report.avx2 = true;
        clear_high();
        auto count = leave();
        report.details.push_back(label + "  ordered keys, " + (simd ? "AVX2" : "scalar") +
                                 " bytes=" + std::to_string(count));
    }
};
} // namespace
void emit_native(obj::Image& image, const std::string& symbol, const ir::Order& plan, Target target,
                 Report& report) {
    OrderCode(image, plan, target).write(symbol, report);
}
} // namespace hap::x64
