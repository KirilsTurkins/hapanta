#include "x64/moments.hpp"
#include "x64/compact_sum.hpp"
#include "ir/modular_sum.hpp"

#include <algorithm>
#include <array>
#include <optional>

namespace hap::x64 {
namespace {
// For a scalar polynomial f(x) = c + bx + ax², a sum needs only n,
// sum(x) and sum(x²). Intermediate instructions here are explicitly
// modular. The bound below must prove every *source* operation and
// every source prefix representable before any result is published.
using Coefficients = std::array<uint32_t, 3>;
struct Proof {
    Coefficients polynomial{};
    std::array<uint32_t, 32> limits{};
    bool constant() const {
        return !polynomial[1] && !polynomial[2];
    }
};

std::optional<Proof> prove(const ir::Kernel& k) {
    using enum ir::Op;
    if (k.algorithm == ir::Algorithm::checked_sum && k.monad && !k.visible && k.type == ir::Element::i32) {
        Proof p;
        p.polynomial[1] = 1;
        for (unsigned i = 0; i < 31; ++i)
            p.limits[i] = uint32_t(INT32_MAX) / ((1u << (i + 1)) - 1);
        return p;
    }
    if (!k.monad || k.type != ir::Element::i32 || k.algorithm != ir::Algorithm::map || k.visible)
        return {};
    std::vector<Coefficients> terms;
    for (const auto& t : k.nodes) {
        Coefficients v{};
        switch (t.op) {
        case right:
            v[1] = 1;
            break;
        case literal:
            v[0] = uint32_t(t.bits);
            break;
        case add:
        case sub:
        case neg:
            for (size_t j = 0; j < v.size(); ++j) {
                auto a = terms[t.a][j];
                v[j] = t.op == neg ? 0u - a : t.op == add ? a + terms[t.b][j] : a - terms[t.b][j];
            }
            break;
        case mul:
            for (size_t i = 0; i < v.size(); ++i)
                for (size_t j = 0; j < v.size(); ++j) {
                    const auto product = terms[t.a][i] * terms[t.b][j];
                    if (i + j < v.size())
                        v[i + j] += product;
                    else if (product)
                        return {};
                }
            break;
        default:
            return {};
        }
        terms.push_back(v);
    }

    Proof p;
    p.polynomial = terms.at(k.result);
    std::vector<uint64_t> bound;
    // Bucket i admits every magnitude with at most i+1 significant bits.
    // AVX2 can therefore pack a pair of input vectors into signed words.
    for (unsigned i = 0; i < 31; ++i) {
        const auto magnitude = (1u << (i + 1)) - 1;
        bound.clear();
        for (const auto& t : k.nodes) {
            uint64_t limit;
            switch (t.op) {
            case right:
                limit = magnitude;
                break;
            case literal: {
                const auto x = uint32_t(t.bits);
                limit = x > INT32_MAX ? 0u - x : x;
                break;
            }
            case neg:
                limit = bound[t.a];
                break;
            case add:
            case sub:
                // The operands must already be representable. Two such
                // i32 values equal modulo 2^32 are equal as signed values.
                limit = t.op == sub && terms[t.a] == terms[t.b] ? 0 : bound[t.a] + bound[t.b];
                break;
            case mul:
                limit = bound[t.a] * bound[t.b];
                break;
            default:
                return {};
            }
            if (limit > INT32_MAX)
                break;
            // Sharpen a folded intermediate only AFTER proving its own
            // operation safe, including both sides of a cancellation.
            const auto& value = terms[bound.size()];
            if (!value[1] && !value[2])
                limit = value[0] > INT32_MAX ? 0u - value[0] : value[0];
            bound.push_back(limit);
        }
        if (bound.size() != k.nodes.size())
            break;
        const auto term = bound[k.result];
        p.limits[i] = term ? uint32_t(INT32_MAX / term) : UINT32_MAX;
    }
    if (p.limits.front() < 32)
        return {};
    return p;
}

class Moments final : public CompactSum {
    const bool zmm;
    const unsigned l2, ahead;
    const Proof& proof;

    void accumulate(unsigned src) {
        instruction(2, 0x1e, false, 5, 0, src); // vpabsd keeps bit 31 for INT_MIN
        regop(0xeb, 1, 2, 2, 5);
        if (proof.polynomial[1])
            regop(0xfe, 1, 0, 0, src);
    }
    void square(unsigned src) {
        instruction(2, 0x40, false, 5, src, src);
        regop(0xfe, 1, 1, 1, 5);
    }
    bool packed() const {
        return !zmm && proof.polynomial[2];
    }
    void words() {
        // Saturation cannot masquerade as an admissible input. Either
        // signed endpoint has absolute magnitude >= 2^14. Treat that
        // whole bucket as unknown and replay the ordered calculation.
        regop(0x6b, 1, 3, 3, 4);
        instruction(2, 0x1d, false, 4, 0, 3); // vpabsw
        regop(0xeb, 1, 2, 2, 4);
        if (proof.polynomial[1]) {
            regop(0xf5, 1, 4, 3, 5); // sum the negated pairs
            regop(0xfe, 1, 0, 0, 4);
        }
        regop(0xf5, 1, 3, 3, 3);
        regop(0xfe, 1, 1, 1, 3);
    }
    void pair(unsigned index) {
        load(3, mem(2, index * 4));
        load(4, mem(2, index * 4 + (zmm ? 64 : 32)));
        if (packed()) {
            words();
            return;
        }
        accumulate(3);
        accumulate(4);
        if (proof.polynomial[2]) {
            square(3);
            square(4);
        }
    }
    // Each iteration consumes eight vectors in increasing address order.
    // On large traversals hint one line per 128 bytes of the next window.
    void stream(unsigned batch, unsigned lead) {
        const auto top = bytes.size();
        const auto group = 16 * batch;
        for (unsigned j = 0; j < 8; ++j) {
            auto offset = 2 * batch * j - group / 2;
            if (lead && (2 * batch * j) % 128 == 0) {
                emit({0x0f, 0x18, 0x88}); // prefetcht0 [rax + displacement]
                word(offset + group * lead);
            }
            memop(0xfe, 1, j % 4, j % 4, {0, -1, 0, offset, {}});
        }
        emit({0x48, 0x05});
        word(group);
        emit({0x49, 0xff, 0xcb}); // dec r11
        resolve(branch(0x85), top);
    }

    // The first argument of this private entry may point to a width
    // established while converting the column. Use the same length
    // table as the in-loop proof, including all intermediate arithmetic.
    std::pair<size_t, size_t> certified(unsigned batch, const std::string& table) {
        const bool linear = !proof.polynomial[2];
        const auto cells = 4 * batch;
        compare(cells);
        auto small = branch(0x82);
        emit({0x48, 0x85, 0xc9});
        auto no_bound = branch(0x84);
        auto unproved = check_limit(table);
        emit({0x4c, 0x89, 0xc9, 0x31, 0xc0}); // rcx = count, rax = index
        if (proof.constant()) {
            // n*c is the entire observation. The width and length
            // checks above proved all the discarded intermediates.
            auto complete = branch(0);
            here(unproved);
            here(no_bound);
            here(small);
            return {0, complete};
        }
        for (unsigned j = 0; j < (linear ? 4u : 2u); ++j)
            regop(0xef, 1, j, j, j);
        if (packed() && proof.polynomial[1])
            regop(0x76, 1, 5, 5, 5);
        if (linear) {
            // Bias the cursor into eight adjacent vectors. All offsets
            // fit a short displacement without an index register.
            emit({0x4d, 0x89, 0xcb, 0x49, 0xc1, 0xeb});
            byte(zmm ? 7 : 6); // r11 = n / cells
            emit({0x48, 0x8d, 0x82});
            word(batch * 8);
            if (ahead) {
                compare(l2 / 4);
                auto resident = branch(0x86);
                // Keep the entire prefetched group inside the column.
                // The last groups use the same local path as short sums.
                emit({0x49, 0x83, 0xeb, uint8_t(ahead)});
                stream(batch, ahead);
                emit({0x41, 0xbb});
                word(ahead);
                here(resident);
            }
            stream(batch, 0);
        }
        auto top = bytes.size();
        if (packed()) {
            for (unsigned j = 0; j < 4; ++j) {
                load(3, mem(2, 64 * j));
                memop(0x6b, 1, 3, 3, mem(2, 64 * j + 32));
                if (proof.polynomial[1]) {
                    regop(0xf5, 1, 4, 3, 5);
                    regop(0xfe, 1, 0, 0, 4);
                }
                regop(0xf5, 1, 3, 3, 3);
                regop(0xfe, 1, 1, 1, 3);
            }
        } else if (!linear) {
            for (unsigned j = 0; j < 8; ++j) {
                load(3, mem(2, 2 * batch * j));
                if (proof.polynomial[1])
                    regop(0xfe, 1, 0, 0, 3);
                square(3);
            }
        }
        if (linear) {
            regop(0xfe, 1, 0, 0, 1);
            regop(0xfe, 1, 2, 2, 3);
            regop(0xfe, 1, 0, 0, 2);
            emit({0x49, 0x83, 0xe1, uint8_t(cells - 1), 0x48, 0x89, 0xc8, 0x4c, 0x29, 0xc8});
        } else {
            add_index(cells);
            decrement(cells);
            compare(cells);
            resolve(branch(0x83), top);
        }
        // Every remaining lane has the same proof. Reuse the ordinary
        // tail and its (possibly tighter) bound for incomplete groups.
        emit({0x4d, 0x85, 0xc9});
        auto complete = branch(0x84);
        regop(0xef, 1, 2, 2, 2);
        auto tail = branch(0);
        here(unproved);
        here(no_bound);
        here(small);
        return {tail, complete};
    }
    // For nonnegative columns the two observables (sum and maximum
    // significant bit) share a load. An unsigned OR includes the sign
    // bit. If any word is negative the signed path remains available.
    size_t nonnegative(unsigned batch) {
        const auto cells = 4 * batch;
        compare(cells);
        auto small = branch(0x82);
        // A cheap screen avoids a redundant pass on mixed-sign data.
        // The final sign check covers every complete vector as well.
        evex = false;
        load(4, mem(2));
        memop(0xeb, 1, 4, 4, mem(2, 32));
        regop(0x50, 0, 11, 0, 4);
        emit({0x45, 0x85, 0xdb});
        auto signed_input = branch(0x85);
        evex = zmm;
        for (auto v : {0u, 1u, 2u, 3u})
            regop(0xef, 1, v, v, v);
        auto top = bytes.size();
        for (unsigned j = 0; j < 4; ++j) {
            load(4, mem(2, 4 * batch * j));
            load(5, mem(2, 4 * batch * j + batch * 2));
            regop(0xfe, 1, 0, 0, 4);
            regop(0xfe, 1, 1, 1, 5);
            regop(0xeb, 1, 2, 2, 4);
            regop(0xeb, 1, 3, 3, 5);
        }
        add_index(cells);
        decrement(cells);
        compare(cells);
        resolve(branch(0x83), top);
        regop(0xfe, 1, 0, 0, 1);
        regop(0xeb, 1, 2, 2, 3);
        if (zmm) {
            instruction(3, 0x3b, true, 2, 0, 4);
            byte(1); // vextracti64x4
            evex = false;
            regop(0xeb, 1, 4, 4, 2);
        }
        regop(0x50, 0, 11, 0, zmm ? 4 : 2);
        emit({0x45, 0x85, 0xdb});
        auto tail = branch(0x84);
        emit({0x49, 0x89, 0xc9, 0x31, 0xc0}); // restore count and index
        here(small);
        here(signed_input);
        evex = zmm;
        return tail;
    }
    void collapse(unsigned src, unsigned op) {
        evex = zmm;
        wide = true;
        if (zmm) {
            instruction(3, 0x3b, true, src, 0, 3);
            byte(1); // vextracti64x4
            evex = false;
            regop(op, 1, src, src, 3);
        }
        instruction(3, 0x19, false, src, 0, 3);
        byte(1); // vextractf128
        wide = false;
        regop(op, 1, src, src, 3);
        for (auto distance : {8u, 4u}) {
            regop(0x73, 1, 3, 3, src); // vpsrldq
            byte(distance);
            regop(op, 1, src, src, 3);
        }
        prefix(1, 0);
        emit({0x7e});
        byte(0xc0u | (src << 3)); // vmovd eax,xmm[src]
    }

  public:
    Moments(obj::Image& os, Target host, const Proof& plan)
        : CompactSum(os), zmm(host.avx512f), l2(host.l2_bytes),
          ahead(l2 >= 65536 && host.l1_data_bytes >= 16384
                    ? std::min(host.l1_data_bytes / 16, 4096u) / (zmm ? 512u : 256u)
                    : 0u),
          proof(plan) {}
    void write(const std::string& symbol, Report& report) {
        const auto begin = start(symbol);
        const auto batch = zmm ? 32u : 16u;
        vex = wide = true;
        evex = zmm;
        obj::Bytes entries;
        for (size_t i = 0; i < proof.limits.size(); ++i)
            obj::put32(entries, packed() && i >= 14 ? 0 : proof.limits[i]);
        auto table = image.constant(entries, 64);
        const auto compact = narrow_input();
        const auto [remainder, certified_sum] = certified(batch, table);
        emit({0x4c, 0x89, 0xc9, 0x31, 0xc0}); // rcx = count, rax = index
        const auto resume = !proof.polynomial[2] && proof.polynomial[1] ? nonnegative(batch) : 0;
        for (unsigned i = 0; i < 3; ++i)
            regop(0xef, 1, i, i, i);
        if (packed() && proof.polynomial[1])
            regop(0x76, 1, 5, 5, 5);
        compare(4 * batch);
        auto short_block = branch(0x82);
        const auto block = bytes.size();
        for (unsigned i = 0; i < 4; i++)
            pair(i * batch);
        add_index(4 * batch);
        decrement(4 * batch);
        compare(4 * batch);
        resolve(branch(0x83), block);
        here(short_block);
        if (resume)
            here(resume);
        if (remainder)
            here(remainder);
        compare(batch);
        auto tail = branch(0x82);
        const auto head = bytes.size();
        pair(0);
        add_index(batch);
        decrement(batch);
        compare(batch);
        resolve(branch(0x83), head);

        here(tail);
        emit({0x4d, 0x85, 0xc9}); // test r9,r9
        auto done = branch(0x84);
        const auto last = bytes.size();
        emit({0xc5, 0xf9, 0x6e, 0x1c, 0x82}); // vmovd xmm3,[rdx+rax*4], zero high lanes
        if (packed()) {
            regop(0xef, 1, 4, 4, 4);
            words();
        } else {
            accumulate(3);
            if (proof.polynomial[2])
                square(3);
        }
        add_index(1);
        decrement(1);
        resolve(branch(0x85), last);
        here(done);

        // A nonzero high bit from any lane selects an inadmissible
        // bucket. Compare the full 64-bit length with the proven limit.
        collapse(2, 0xeb);
        if (packed())
            emit({0x89, 0xc2, 0xc1, 0xea, 16, 0x09, 0xd0, 0x0f, 0xb7, 0xc0}); // combine halves
        emit({0x83, 0xc8, 1, 0x0f, 0xbd, 0xc0, 0x4c, 0x8d, 0x1d});            // bsr eax,eax
        ref(table);
        emit({0x41, 0x8b, 0x04, 0x83, 0x48, 0x39, 0xc1}); // eax = lengths[eax], cmp rcx,rax
        auto replay = branch(0x87);
        const auto finish_sum = bytes.size();
        here(certified_sum);
        emit({0x69, 0xc9}); // imul ecx,ecx,c
        word(proof.polynomial[0]);
        for (unsigned i = 0; i < 2; ++i) {
            const auto c = proof.polynomial[i + 1];
            const auto coefficient = i == 0 && packed() ? 0u - c : c;
            if (!coefficient)
                continue;
            collapse(i, 0xfe);
            if (coefficient != 1) {
                byte(0x69);
                byte(0xc0);
                word(coefficient);
            }
            emit({0x01, 0xc1});
        }
        emit({0x41, 0x89, 0x08, 0x31, 0xc0}); // [r8] = ecx, success
        clear_high();
        byte(0xc3);
        const auto decline = bytes.size();
        here(replay);
        emit({0xb8, 1, 0, 0, 0});
        clear_high();
        byte(0xc3);
        if (!proof.polynomial[2]) {
            here(compact);
            narrow_sums(table, finish_sum, decline, proof.constant());
        } else
            resolve(compact, decline);
        finish();
        report.avx = report.avx2 = true;
        if (zmm)
            report.avx512f = true;
        report.details.push_back(
            symbol + "  bounded polynomial sum, checked fallback  lanes=" + std::to_string(batch / 2) +
            " bytes=" + std::to_string(bytes.size() - begin) + ", conversion width proof" +
            (proof.constant() ? ", constant result from length" : "") +
            (!proof.polynomial[2] && proof.polynomial[1] ? ", direct compact u8/u16" : "") +
            (!proof.polynomial[2] && proof.polynomial[1] && ahead
                 ? ", sequential prefetch=" + std::to_string(batch * 16 * ahead) + " bytes beyond " +
                       std::to_string(l2 / 1024) + " KiB"
                 : ""));
    }
};
} // namespace

bool emit_moments(obj::Image& image, const ir::Kernel& k, Target target, Report& report) {
    if (target.scalar || !target.avx2)
        return false;
    const auto plan = prove(k);
    if (!plan)
        return false;
    Moments(image, target, *plan).write(k.symbol + "$moments", report);
    return true;
}

namespace {
// Sum absolute magnitudes as well as signed values. The orbit guard
// caps the count at INT32_MAX, so the 64-bit bound cannot wrap.
struct SafeSum : Encoder {
    explicit SafeSum(obj::Image& os) : Encoder(os) {}
    void write(const std::string& symbol, Report& report) {
        const auto begin = start(symbol);
        // Scalar orbit uses dword loads. Ask for the full-width view
        // if the runtime offered a compact column.
        emit({0x83, 0x79, uint8_t(offsetof(rt::ReductionInput, width)), 4});
        auto full = branch(0x84);
        emit({0xb8, 1, 0, 0, 0, 0xc3});
        here(full);
        emit({0x31, 0xc0, 0x45, 0x31, 0xd2, 0x45, 0x31, 0xdb});
        auto head = bytes.size();
        emit({0x48, 0x63, 0x0c, 0x82, 0x41, 0x01, 0xca, 0x48, 0x85, 0xc9});
        auto positive = branch(0x89);
        emit({0x48, 0xf7, 0xd9});
        here(positive);
        emit({0x49, 0x01, 0xcb, 0x48, 0xff, 0xc0, 0x4c, 0x39, 0xc8});
        resolve(branch(0x82), head);
        emit({0x45, 0x89, 0x10, 0x4c, 0x89, 0xd8, 0x48, 0xc1, 0xe8, 31, 0xc3});
        finish();
        report.details.push_back(symbol +
                                 "  bounded scalar orbit, bytes=" + std::to_string(bytes.size() - begin));
    }
};
} // namespace
void emit_native(obj::Image& image, const std::string& symbol, const ir::ModularSum&, Target target,
                 Report& report) {
    if (!target.avx2 || target.scalar)
        return SafeSum(image).write(symbol, report);
    ir::Kernel k;
    k.type = ir::Element::i32;
    k.algorithm = ir::Algorithm::checked_sum;
    k.monad = true;
    auto plan = prove(k);
    Moments(image, target, *plan).write(symbol, report);
}
} // namespace hap::x64
