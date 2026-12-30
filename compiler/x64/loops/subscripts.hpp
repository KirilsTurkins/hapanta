#pragma once
#include "ir/loop.hpp"
#include <vector>

namespace hap::x64::loops {
using Op = ir::LoopOp;
using Id = ir::LoopId;
namespace proof {
// Facts hold only on the current structured path. A bound on a
// mutable local would need a version, so only accept immutable names.
class Subscripts {
    const std::vector<ir::LoopStep>& code;
    struct Bound {
        Id value, limit;
        bool strict;
    };
    std::vector<Bound> bounds;

    bool within(Id count, Id length) const {
        if (count == length)
            return true;
        for (auto v : bounds)
            if (v.value == count && v.limit == length)
                return true;
        return false;
    }
    bool fits_port(Id length, unsigned port) const {
        auto is_extent = [&](Id id) { return code[id].op == Op::field && code[id].value == port; };
        if (is_extent(length))
            return true;
        for (auto v : bounds)
            if (v.value == length && is_extent(v.limit))
                return true;
        return false;
    }
    bool contains(Id count, unsigned port, int64_t stride, int64_t offset) const {
        auto length = count;
        auto division = code[length];
        if (division.op == Op::quotient && code[division.b].op == Op::literal &&
            code[division.b].value == stride)
            length = division.a;
        else if (stride != 1)
            return false;
        int64_t prefix = 0;
        auto slice = code[length];
        if (slice.op == Op::sub && code[slice.b].op == Op::literal) {
            prefix = code[slice.b].value;
            length = slice.a;
        }
        return prefix >= 0 && prefix <= INT32_MAX && offset < prefix + stride && fits_port(length, port);
    }

  public:
    explicit Subscripts(const std::vector<ir::LoopStep>& steps) : code(steps) {}
    size_t mark() const {
        return bounds.size();
    }
    void restore(size_t m) {
        bounds.resize(m);
    }
    void below(Id value, Id limit, bool strict = true) {
        if (code[value].op != Op::local && code[limit].op != Op::local)
            bounds.push_back({value, limit, strict});
    }
    bool ordered(Id left, Id right, bool strict) const {
        if (code[left].op == Op::local || code[right].op == Op::local)
            return false;
        auto y = code[right];
        if (y.op == Op::add && y.a == left && code[y.b].op == Op::literal && code[y.b].value >= int(strict))
            return true;
        auto x = code[left];
        if (!strict && x.op == Op::add && code[x.b].op == Op::literal && code[x.b].value == 1) {
            // i+1 <= n iff i < n. The addition must still be checked
            // independently when its range may overflow.
            left = x.a;
            strict = true;
        }
        for (auto v : bounds)
            if (v.value == left && (!strict || v.strict) && within(v.limit, right))
                return true;
        return false;
    }
    struct Address {
        Id index;
        unsigned shift;
        int64_t displacement;
    };
    // Given 0 <= i < floor((len - prefix) / stride), every
    // stride*i + k for 0 <= k < prefix + stride lies in the buffer.
    // The checked load or store can also use native scaled addressing.
    template <class Nonnegative> Address prove(Id index, unsigned port, Nonnegative nonnegative) const {
        int64_t offset = 0, stride = 1;
        Id base = index;
        for (int level = 0; level < 6; ++level) {
            auto v = code[base];
            if (v.op != Op::add || code[v.b].op != Op::literal || code[v.b].value < 0 ||
                code[v.b].value > INT32_MAX - offset)
                break;
            offset += code[v.b].value;
            base = v.a;
        }
        auto scaled = code[base];
        Id row = base;
        if (scaled.op == Op::mul && code[scaled.b].op == Op::literal) {
            stride = code[scaled.b].value;
            row = scaled.a;
        }
        if (stride <= 0 || stride > INT32_MAX || code[row].op == Op::local || !nonnegative(row))
            return {};
        for (auto v : bounds)
            if (v.strict && v.value == row && contains(v.limit, port, stride, offset)) {
                if (stride == 2 || stride == 4 || stride == 8)
                    return {row, stride == 2 ? 1u : stride == 4 ? 2u : 3u, offset};
                return {base, 0, offset};
            }
        return {};
    }
};
} // namespace proof
} // namespace hap::x64::loops
