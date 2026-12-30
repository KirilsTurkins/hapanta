#pragma once
#include "ir/bands.hpp"
#include "x64/int_pack.hpp"

#include <algorithm>
#include <array>

namespace hap::x64 {
// A signed saturating pack preserves both sides of any cut strictly
// above INT16_MIN and at most INT16_MAX. A shared reflection can move
// a distant cluster of cuts into this window if a width proof ensures
// that subtracting the input from the new origin cannot overflow.
struct Thresholds {
    struct Cut {
        int32_t level;
        bool below;
        uint16_t bias = 0;
    };
    unsigned size = 0;
    bool bands = false, previous = false, pair = false;
    uint32_t limit = UINT32_MAX;
    int32_t origin = 0;
    std::array<Cut, 4> cuts{};

    explicit Thresholds(const ir::Statistics& p) {
        using enum ir::ElementOp;
        if (p.shape.rank != 1 || p.shape.columns || !p.constants.empty() || p.totals.empty() ||
            p.totals.size() > cuts.size() || p.planes.size() > 2 ||
            (p.shape.previous && p.planes.size() != 1))
            return;
        if (intervals(p))
            return;
        if (p.planes.size() != 1 || p.shape.previous || p.totals.size() < 2 || p.limit() != UINT32_MAX)
            return;
        std::array<int64_t, 4> levels{};
        int64_t lo = INT64_MAX, hi = INT64_MIN;
        unsigned n = 0;
        for (auto total : p.totals) {
            auto v = p.cells[total.cell];
            if (!total.count || v.op != greater)
                return;
            bool below = p.cells[v.a].op == constant;
            auto bound = p.cells[below ? v.a : v.b];
            if (bound.op != constant || p.cells[below ? v.b : v.a].op != read)
                return;
            const auto t = int64_t(bound.value) + int(!below);
            levels[n] = t;
            cuts[n++].below = below;
            lo = std::min(lo, t);
            hi = std::max(hi, t);
        }
        if (lo <= INT16_MIN)
            return;
        if (hi > INT16_MAX) {
            // x >= t  iff  origin - x < origin - t + 1
            if (hi - lo > 65534)
                return;
            reflect = true;
            origin = int32_t(hi + INT16_MIN);
            for (unsigned j = 0; j < n; ++j) {
                levels[j] = int64_t(origin) - levels[j] + 1;
                cuts[j].below = !cuts[j].below;
            }
        }
        for (unsigned j = 0; j < n; ++j)
            cuts[j].level = int32_t(levels[j]) - int(!cuts[j].below);
        size = n;
    }

    bool reflected() const {
        // An origin of zero is also possible when the upper cut is 32768.
        return reflect;
    }
    unsigned registers() const {
        return size ? (bands ? 3 : 2) * size + 4 : 0;
    }

  private:
    bool reflect = false;
    bool intervals(const ir::Statistics& p) {
        ir::BandProof proof(p);
        unsigned n = 0;
        for (auto total : p.totals) {
            if (!total.count)
                return false;
            auto hit = proof.packed(total.cell);
            if (!hit)
                return false;
            // Shift lo to the smallest signed word. In this order
            // membership is one strict signed comparison, even if an
            // out-of-range value wraps around during the translation.
            auto last = INT16_MIN + hit->hi - hit->lo;
            cuts[n++] = {int32_t(last + hit->inside), hit->inside, uint16_t(INT16_MIN - hit->lo)};
        }
        size = n;
        bands = true;
        previous = p.shape.previous;
        pair = p.planes.size() == 2;
        limit = p.limit();
        if (previous || pair)
            limit = std::min(limit, uint32_t(INT32_MAX));
        return true;
    }
};

// Only rank-one comparisons are admitted. Leave a dword sum for each
// cut in its normal register and RAX at the first unconsumed cell.
class PackedCounts : public IntPack {
  protected:
    explicit PackedCounts(obj::Image& os) : IntPack(os) {}
    std::vector<size_t> count_groups(const Thresholds& plan) {
        std::vector<size_t> ordinary;
        emit({0x48, 0x83, 0xfa, uint8_t(plan.previous ? 80 : 64)});
        ordinary.push_back(branch(0x82));
        // At most 65535 hits per unsigned word before widening.
        emit({0x48, 0x81, 0xfa});
        word((1u << 20) - 1);
        ordinary.push_back(branch(0x87));
        if (plan.reflected()) {
            emit({0x41, 0x83});
            modrm(7, {9, -1, 0, unsigned(offsetof(StatisticsFrame, upper)), {}});
            byte(0);
            ordinary.push_back(branch(0x8c)); // A signed/unknown domain
        }
        if (plan.limit != UINT32_MAX) {
            // Prove all original arithmetic before any simplification.
            // Nonnegative readings also make a new i32 subtraction safe.
            for (unsigned j = 0; j < (plan.pair ? 2u : 1u); ++j) {
                emit({0x41, 0x81});
                modrm(7, {9, -1, 0, unsigned(offsetof(StatisticsFrame, upper)) + 4 * j, {}});
                word(plan.limit);
                ordinary.push_back(branch(0x87));
            }
        }
        const unsigned n = plan.size, center = (plan.bands ? 3 : 2) * n, x = center + 1, y = x + 1, t = y + 1;
        if (plan.reflected())
            constant(center, [&](unsigned) { return uint32_t(plan.origin); });
        for (unsigned j = 0; j < n; ++j) {
            regop(0xef, 1, j, j, j);
            constant(n + j, [&](unsigned) { return 0x10001u * uint16_t(plan.cuts[j].level); });
            if (plan.bands)
                constant(2 * n + j, [&](unsigned) { return 0x10001u * plan.cuts[j].bias; });
        }
        emit({0x4c, 0x8b, 0x11, 0x31, 0xc0, 0x49, 0x89, 0xd0, 0x49, 0x83, 0xe0, 0xf0}); // r8 = n & -16
        if (plan.pair)
            emit({0x4c, 0x8b, 0x59, 8});
        auto emit_group = [&](unsigned offset, bool first = false) {
            Memory a{10, 0, 2, offset, {}}, b{10, 0, 2, offset + 32, {}};
            if (plan.previous || plan.pair) {
                Memory c = plan.previous ? Memory{10, 0, 2, offset - 4, {}} : Memory{11, 0, 2, offset, {}};
                Memory d =
                    plan.previous ? Memory{10, 0, 2, offset + 28, {}} : Memory{11, 0, 2, offset + 32, {}};
                if (first)
                    c = Memory{9, -1, 0, unsigned(offsetof(StatisticsFrame, first)), {}};
                load(x, a);
                load(y, b);
                memop(0xfa, 1, x, x, c);
                memop(0xfa, 1, y, y, d);
                regop(0x6b, 1, x, x, y);
            } else if (plan.reflected()) {
                memop(0xfa, 1, x, center, a);
                memop(0xfa, 1, y, center, b);
                regop(0x6b, 1, x, x, y);
            } else {
                load(x, a);
                memop(0x6b, 1, x, x, b); // vpackssdw
            }
            for (unsigned j = 0; j < n; ++j) {
                const auto below = plan.cuts[j].below;
                if (plan.bands)
                    regop(0xfd, 1, t, x, 2 * n + j);
                auto value = plan.bands ? t : x;
                regop(0x65, 1, t, below ? n + j : value, below ? value : n + j);
                regop(0xf9, 1, j, j, t);
            }
        };
        if (plan.previous) {
            // The first predecessor is supplied by the source expression.
            // Never access a cell before the beginning of a borrowed slice.
            emit_group(0, true);
            emit({0x48, 0x83, 0xc0, 16});
        }
        // At least 64 cells remain. Use four groups in the main loop.
        emit({0x49, 0x83, 0xe8, 48});
        auto top = bytes.size();
        for (unsigned group = 0; group < 4; ++group)
            emit_group(group * 64);
        emit({0x48, 0x83, 0xc0, 64, 0x4c, 0x39, 0xc0});
        resolve(branch(0x82), top);
        emit({0x49, 0x83, 0xc0, 48, 0x4c, 0x39, 0xc0});
        auto after = branch(0x83);
        top = bytes.size();
        emit_group(0);
        emit({0x48, 0x83, 0xc0, 16, 0x4c, 0x39, 0xc0});
        resolve(branch(0x82), top);
        here(after);
        constant(center, [](unsigned) { return 0xffffu; });
        for (unsigned j = 0; j < n; ++j) {
            regop(0x72, 1, 2, t, j); // vpsrld
            byte(16);
            regop(0xdb, 1, j, j, center);
            regop(0xfe, 1, j, j, t);
        }
        return ordinary;
    }
};
} // namespace hap::x64
