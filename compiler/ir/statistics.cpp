#include "ir/statistics.hpp"
#include "ir/plane_pairs.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <limits>

namespace hap::ir {
// A successful bound proves every source expression, including a
// computed border that a later window discards. The folded value has a
// separate all-prefix check using the magnitudes of actual summands.
uint32_t Statistics::limit() const {
    using enum ElementOp;
    auto admits = [&](uint64_t magnitude) {
        std::array<uint64_t, 128> bound{};
        size_t i = 0;
        for (auto v : cells) {
            const auto x = bound[v.a], y = bound[v.b];
            uint64_t n = 0;
            switch (v.op) {
            case read:
            case fixed:
            case previous:
                n = magnitude;
                break;
            case constant:
                n = uint64_t(v.value < 0 ? -int64_t(v.value) : v.value);
                break;
            case add:
            case sub:
                n = x + y;
                break;
            case mul:
                n = x * y;
                break;
            case minimum:
            case maximum:
                n = std::max(x, y);
                break;
            case abs:
            case masked:
                n = x;
                break;
            default:
                break;
            }
            if ((v.op == add || v.op == sub || v.op == mul || v.op == abs) && n > INT32_MAX)
                return false;
            bound[i++] = n;
        }
        return true;
    };
    if (admits(uint64_t{1} << 31))
        return UINT32_MAX;
    for (unsigned i = 31; i; --i) {
        const auto cap = (1u << i) - 1;
        if (admits(cap))
            return cap;
    }
    return 0;
}
bool Statistics::valid() const {
    using enum ElementOp;
    if ((shape.rank != 1 && shape.rank != 2) || shape.rows > 255 || shape.columns > 255 ||
        (shape.rank == 1 && shape.rows) || planes.empty() || planes.size() > 3 || constants.size() > 8 ||
        shape.planes != planes.size() || shape.constants != constants.size() ||
        shape.parameter != parameter.valid() || cells.empty() || cells.size() > 128 || totals.empty() ||
        totals.size() > 4 || answer.empty() || answer.size() > 16)
        return false;
    for (auto& p : planes)
        if (!p.source.valid() || p.index > shape.rows)
            return false;
    for (auto& c : constants)
        if (!c.source.valid() || c.index > 255)
            return false;
    std::vector<bool> flags;
    bool lag = false;
    for (auto v : cells) {
        bool flag = false;
        if (v.a >= 128 || v.b >= 128)
            return false;
        switch (v.op) {
        case read:
            if (v.a >= planes.size() || v.b > shape.columns)
                return false;
            break;
        case previous:
            if (shape.rank != 1 || shape.columns || v.a != 0 || v.b != 0 || v.value != 0)
                return false;
            lag = true;
            break;
        case fixed:
            if (v.a >= constants.size())
                return false;
            break;
        case constant:
            break;
        case abs:
        case inverse:
            if (v.a >= flags.size() || flags[v.a] != (v.op == inverse))
                return false;
            flag = v.op == inverse;
            break;
        default: {
            if (v.op > masked || v.a >= flags.size() || v.b >= flags.size())
                return false;
            const bool logical = v.op == both || v.op == either;
            if (flags[v.a] != logical || flags[v.b] != (logical || v.op == masked))
                return false;
            flag = logical || v.op == greater || v.op == equal;
            break;
        }
        }
        flags.push_back(flag);
    }
    if (lag != shape.previous || !limit())
        return false;
    if (limit() != UINT32_MAX) {
        // With dimensions at least twice the crop, the four corner
        // reads cover every original input. The emitter observes all four.
        for (auto& p : planes)
            for (unsigned y : {0u, shape.rows})
                for (unsigned x : {0u, shape.columns})
                    if (!std::ranges::any_of(cells, [&](auto v) {
                            return v.op == read && planes[v.a] == Projection{p.source, y} && v.b == x;
                        }))
                        return false;
    }
    for (auto t : totals)
        if (t.cell >= flags.size() || flags[t.cell] != t.count)
            return false;
    using Op = ScalarFormula::Op;
    for (size_t i = 0; i < answer.size(); ++i) {
        auto x = answer[i];
        if (x.op > Op::mul || (x.op == Op::value && x.a >= totals.size()) ||
            (x.op == Op::parameter && !shape.parameter) || (x.op >= Op::add && (x.a >= i || x.b >= i)))
            return false;
    }
    return shape.exact ||
           (answer.size() == 1 && answer.front().op == Op::value && !totals[answer.front().a].count);
}
bool Statistics::dyad() const {
    auto left = [](auto& p) { return p.source.base == 2; };
    return parameter.base == 2 || std::ranges::any_of(planes, left) || std::ranges::any_of(constants, left);
}
uint64_t Statistics::layout() const {
    const auto format = PlanePair(*this).format(*this);
    return shape.encode() | (uint64_t(format) << 29) | (uint64_t(limit()) << 32);
}

std::string Statistics::metadata() const {
    std::string info;
    for (size_t i = 0; i < planes.size(); ++i) {
        const auto& p = planes[i];
        if (i && p.source == planes[i - 1].source)
            info += repeat_plane;
        else
            info += p.source.encode();
        info += char(p.index);
    }
    for (const auto& c : constants)
        info += c.source.encode() + char(c.index);
    if (shape.parameter)
        info += parameter.encode();
    return info;
}
} // namespace hap::ir
