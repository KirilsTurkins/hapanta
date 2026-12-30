#pragma once
#include "ir/statistics.hpp"

#include <algorithm>
#include <array>
#include <optional>

namespace hap::ir {
// A count can often be evaluated by testing the preimage of a comparison
// on a single input, a difference of two inputs or a first difference.
// A union of two rays is the complement of an interval. Keep the two
// cases separate so that constants and strict comparisons stay exact.
struct Band {
    int64_t lo = INT32_MIN, hi = INT32_MAX;
    bool inside = true;
};

class BandProof {
    using Op = ElementOp;
    struct Line {
        // Limits on all terms guarantee signed i64 room even for a
        // coefficient product. A failed proof leaves the DAG intact.
        int64_t x = 0, y = 0, c = 0;
        bool valid = false;
        static Line make(int64_t x, int64_t y, int64_t c) {
            auto fits = [](int64_t n) { return n >= INT32_MIN && n <= INT32_MAX; };
            return {x, y, c, fits(x) && fits(y) && fits(c)};
        }
        Line times(int64_t factor) const {
            return valid ? make(x * factor, y * factor, c * factor) : Line{};
        }
    };
    const Statistics& graph;
    std::array<Line, 128> forms{};
    bool difference;

    Line line(CellOp v) const {
        switch (v.op) {
        case Op::read:
            return Line::make(v.a == 0, v.a == 1, 0);
        case Op::previous:
            return Line::make(0, 1, 0);
        case Op::constant:
            return Line::make(0, 0, v.value);
        default:
            break;
        }
        const auto& a = forms[v.a];
        const auto& b = forms[v.b];
        if (!a.valid || !b.valid)
            return {};
        if (v.op == Op::add || v.op == Op::sub) {
            int sign = v.op == Op::add ? 1 : -1;
            return Line::make(a.x + sign * b.x, a.y + sign * b.y, a.c + sign * b.c);
        }
        if (v.op == Op::mul) {
            if (!a.x && !a.y)
                return b.times(a.c);
            if (!b.x && !b.y)
                return a.times(b.c);
        }
        return {};
    }
    // Intersect the interval with a <= b + bias. In the two-input
    // case the entire comparison must depend on x and y only via x-y.
    bool intersect(Band& band, Line a, Line b, int bias) const {
        if (!a.valid || !b.valid)
            return false;
        const int64_t scale = a.x - b.x;
        const int64_t bound = b.c - a.c + bias;
        if (difference && a.y - b.y != -scale)
            return false;
        if (!scale)
            return bound >= 0;
        auto divisor = scale < 0 ? -scale : scale;
        auto floor = bound / divisor - (bound % divisor < 0);
        if (scale > 0)
            band.hi = std::min(band.hi, floor);
        else
            band.lo = std::max(band.lo, -floor);
        return band.lo <= band.hi;
    }
    bool at_most(Band& band, unsigned a, unsigned b, int bias, unsigned& fuel) const {
        if (!fuel)
            return false;
        --fuel;
        const auto x = graph.cells[a], y = graph.cells[b];
        if (x.op == Op::maximum)
            return at_most(band, x.a, b, bias, fuel) && at_most(band, x.b, b, bias, fuel);
        if (y.op == Op::minimum)
            return at_most(band, a, y.a, bias, fuel) && at_most(band, a, y.b, bias, fuel);
        if (x.op == Op::abs)
            return intersect(band, forms[x.a], forms[b], bias) &&
                   intersect(band, forms[x.a].times(-1), forms[b], bias);
        return intersect(band, forms[a], forms[b], bias);
    }
    bool restrict_to(Band& band, unsigned id, bool want, unsigned& fuel) const {
        if (!fuel)
            return false;
        --fuel;
        const auto v = graph.cells[id];
        if (v.op == Op::greater)
            return want ? at_most(band, v.b, v.a, -1, fuel) : at_most(band, v.a, v.b, 0, fuel);
        if (v.op == Op::equal && want)
            return at_most(band, v.a, v.b, 0, fuel) && at_most(band, v.b, v.a, 0, fuel);
        if (v.op == Op::inverse)
            return restrict_to(band, v.a, !want, fuel);
        if ((want && v.op == Op::both) || (!want && v.op == Op::either))
            return restrict_to(band, v.a, want, fuel) && restrict_to(band, v.b, want, fuel);
        return false;
    }

  public:
    explicit BandProof(const Statistics& p) : graph(p), difference(p.shape.previous || p.planes.size() == 2) {
        for (size_t i = 0; i < p.cells.size(); ++i)
            forms[i] = line(p.cells[i]);
    }
    // Only the interior of a signed word survives a saturating pack
    // without ambiguity. All other predicates use ordinary dword code.
    std::optional<Band> packed(unsigned id) const {
        for (bool want : {true, false}) {
            Band band;
            unsigned fuel = 128;
            if (restrict_to(band, id, want, fuel) && band.lo > INT16_MIN && band.hi < INT16_MAX) {
                band.inside = want;
                return band;
            }
        }
        return {};
    }
};
} // namespace hap::ir
