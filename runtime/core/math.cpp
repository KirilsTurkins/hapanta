#include "core/checked.hpp"
#include "core/projection.hpp"

#include <type_traits>

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace hap::rt {
namespace {
using M = Math;
bool comparison(M op) {
    return op >= M::equal && op <= M::ge;
}
bool logical(M op) {
    return op >= M::land && op <= M::lnot;
}
bool bitwise(M op) {
    return op >= M::band;
}
template <class T> int compare(const T& a, const T& b) {
    return (a > b) - (a < b);
}

template <class T> T fp(M op, T a, T b) {
    switch (op) {
    case M::add:
        return a + b;
    case M::sub:
        return a - b;
    case M::mul:
        return a * b;
    case M::div:
        return a / b;
    case M::negate:
        return -b;
    case M::absolute:
        return std::abs(b);
    case M::root:
        return std::sqrt(b);
    case M::reciprocal:
        return T(1) / b;
    case M::sign:
        return b == 0 || std::isnan(b) ? b : std::copysign(T(1), b);
    case M::floor:
        return std::floor(b);
    case M::ceiling:
        return std::ceil(b);
    case M::exp:
        return std::exp(b);
    case M::log:
        return std::log(b);
    case M::logbase:
        if (!std::isfinite(a) || a <= 0 || a == 1)
            return std::numeric_limits<T>::quiet_NaN();
        if (a == 2)
            return std::log2(b);
        return std::log(b) / std::log(a);
    case M::min:
    case M::max:
        return extreme(op, a, b);
    default:
        throw std::invalid_argument("unsupported floating operation");
    }
}

} // namespace
Exact number_op(M op, const Exact& a, const Exact& b) {
    switch (op) {
    case M::add:
        return a + b;
    case M::sub:
        return a - b;
    case M::mul:
        return a * b;
    case M::div:
        return a / b;
    case M::min:
        return std::min(a, b);
    case M::max:
        return std::max(a, b);
    case M::negate:
        return -b;
    case M::absolute:
        return b.n.neg() ? -b : b;
    case M::sign:
        return b.n.zero() ? 0 : b.n.neg() ? -1 : 1;
    case M::reciprocal:
        return Exact(1) / b;
    case M::floor:
    case M::ceiling: {
        auto [q, r] = divide(b.n, b.d);
        if (!r.zero()) {
            if (op == M::floor && r.neg())
                q = q - 1;
            if (op == M::ceiling && !r.neg())
                q = q + 1;
        }
        return q;
    }
    case M::residue: {
        if (a.n <= 0)
            throw std::domain_error("modulus must be positive");
        auto r = divide(b.n, a.n).second;
        return r.neg() ? r + a.n : r;
    }
    case M::power:
        return power(a, b.n.unsigned64());
    case M::factorial:
        return factorial(b.n.unsigned64());
    case M::choose: {
        const auto n = b.n.unsigned64();
        return binomial(n, a.n.unsigned64());
    }
    default:
        throw std::invalid_argument("unsupported exact operation");
    }
}
int32_t checked_i32(M op, int32_t x, int32_t y) {
    return checked_fixed(op, x, y);
}
namespace {
bool test(M op, int d) {
    if (d == 2)
        return op == M::ne; // unordered
    switch (op) {
    case M::equal:
        return d == 0;
    case M::ne:
        return d != 0;
    case M::lt:
        return d < 0;
    case M::le:
        return d <= 0;
    case M::gt:
        return d > 0;
    case M::ge:
        return d >= 0;
    default:
        throw std::logic_error("unexpected comparison");
    }
}
} // namespace

int compare_at(const V& a, size_t i, const V& b, size_t j) {
    switch (a.kind) {
    case Kind::f32: {
        auto x = a.get<Singles>()[i], y = b.get<Singles>()[j];
        return std::isnan(x) || std::isnan(y) ? 2 : compare(x, y);
    }
    case Kind::f64: {
        auto x = a.get<Doubles>()[i], y = b.get<Doubles>()[j];
        return std::isnan(x) || std::isnan(y) ? 2 : compare(x, y);
    }
    case Kind::i32:
        return compare(a.get<Ints>()[i], b.get<Ints>()[j]);
    case Kind::text:
        return compare(a.get<Strings>()[i], b.get<Strings>()[j]);
    case Kind::character:
        return compare(a.get<Characters>()[i], b.get<Characters>()[j]);
    case Kind::flag:
        return compare(a.get<Flags>()[i], b.get<Flags>()[j]);
    default:
        if (fixed(a.kind))
            return with_fixed(a.kind, [&]<class T> {
                return compare(a.get<std::vector<T>>()[i], b.get<std::vector<T>>()[j]);
            });
        if (exact(a.kind))
            return compare(a.get<Numbers>()[i], b.get<Numbers>()[j]);
        return identical(cell(a, i), cell(b, j)) ? 0 : 1;
    }
}
Kind result_kind(M op, Kind a, Kind b) {
    const bool incompatible = a != Kind::any && a != b && !(exact(a) && exact(b));
    if (incompatible)
        throw std::invalid_argument(std::string("cannot combine ") + spelling(a) + " and " + spelling(b));
    if (comparison(op)) {
        if (op != M::equal && op != M::ne && b > Kind::character)
            throw std::invalid_argument("unordered element form");
        return Kind::flag;
    }
    if (logical(op)) {
        if (b != Kind::flag)
            throw std::invalid_argument("logical operation expects flags");
        return Kind::flag;
    }
    if (bitwise(op) && !fixed(b))
        throw std::invalid_argument("bitwise operation needs fixed integers");
    if (op == M::root || op == M::exp || op == M::log || op == M::logbase) {
        if (!floating(b))
            throw std::invalid_argument("expected f32 or f64");
        return b;
    }
    if (op == M::choose || op == M::factorial || op == M::residue || op == M::power) {
        if (b != Kind::integer || (op != M::power && a == Kind::rational))
            throw std::invalid_argument("expected ℤ");
        return op == M::power ? a : b;
    }
    if (op == M::div || op == M::reciprocal) {
        if (fixed(b))
            throw std::invalid_argument("division requires exact or floating inputs");
        if (exact(b))
            return Kind::rational;
    }
    if (b == Kind::rational && (op == M::floor || op == M::ceiling))
        return Kind::integer;
    if (exact(b))
        return a == Kind::rational ? a : b;
    if (fixed(b) || floating(b))
        return b;
    throw std::invalid_argument("expected numeric data");
}

namespace {
struct Traversal {
    const Shape& frame;
    Projection l, r;
    size_t size, span;
    Site site;
    Traversal(const Shape& axes, P left, const V& right, Site where)
        : frame(axes), l(left, axes), r(&right, axes), size(volume(axes)),
          span(size ? common_span(axes, l, r) : 1), site(where) {}

    template <class F> void apply(F f) const {
        size_t i = 0;
        const size_t dx = !l.fixed, dy = !r.fixed;
        try {
            while (i < size) {
                size_t x = l.index(i, frame), y = r.index(i, frame);
                const auto end = i + span;
                for (; i < end; ++i, x += dx, y += dy)
                    f(i, x, y);
            }
        } catch (const std::exception& e) {
            fault(site, e.what(), i);
        }
    }

    template <class T, class F> void map(P a, const V& b, V& out, F operation) const {
        using Buffer = std::vector<T>;
        const T zero{};
        const auto* left = a ? a->get<Buffer>().data() : &zero;
        const auto* right = b.get<Buffer>().data();
        auto* dst = out.write<Buffer>().data();
        apply([&](size_t i, size_t x, size_t y) { dst[i] = operation(left[x], right[y]); });
    }
    template <class Buffer> void compare_values(M op, const V& a, const V& b, Flags& dst) const {
        const auto& left = a.get<Buffer>();
        const auto& right = b.get<Buffer>();
        apply([&](size_t i, size_t x, size_t y) {
            const auto order = left[x] <=> right[y];
            if constexpr (std::is_floating_point_v<typename Buffer::value_type>) {
                if (order == std::partial_ordering::unordered) {
                    dst[i] = op == M::ne;
                    return;
                }
            }
            dst[i] = test(op, (order > 0) - (order < 0));
        });
    }
};
} // namespace

V math(Math op, P a, const V& b, Site site) {
    auto axes = a ? agree(a->shape, b.shape) : b.shape;
    const auto kind = result_kind(op, a ? a->kind : Kind::any, b.kind);
    if (b.form || (a && a->form))
        return form(kind, std::move(axes));
    Traversal walk(axes, a, b, site);
    if (!walk.size)
        return allocate(form(kind), axes);
    if (exact(kind)) {
        const Exact zero;
        const auto* left = a ? a->get<Numbers>().data() : &zero;
        const auto* right = b.get<Numbers>().data();
        Numbers dst;
        if (walk.size > dst.max_size())
            throw std::overflow_error("array exceeds addressable size");
        dst.reserve(walk.size);
        walk.apply([&](size_t, size_t x, size_t y) { dst.push_back(number_op(op, left[x], right[y])); });
        return stored(kind, std::move(dst), std::move(axes));
    }
    auto out = allocate(form(kind), axes);
    if (comparison(op)) {
        auto& dst = out.write<Flags>();
        if (a->kind == Kind::f32)
            walk.compare_values<Singles>(op, *a, b, dst);
        else if (a->kind == Kind::f64)
            walk.compare_values<Doubles>(op, *a, b, dst);
        else if (fixed(a->kind))
            with_fixed(a->kind, [&]<class T> { walk.compare_values<std::vector<T>>(op, *a, b, dst); });
        else if (exact(a->kind))
            walk.compare_values<Numbers>(op, *a, b, dst);
        else if (a->kind == Kind::flag)
            walk.compare_values<Flags>(op, *a, b, dst);
        else if (a->kind == Kind::text)
            walk.compare_values<Strings>(op, *a, b, dst);
        else if (a->kind == Kind::character)
            walk.compare_values<Characters>(op, *a, b, dst);
        else
            walk.apply([&](size_t i, size_t x, size_t y) { dst[i] = test(op, compare_at(*a, x, b, y)); });
    } else if (logical(op)) {
        walk.map<uint8_t>(a, b, out, [=](bool l, bool r) {
            return op == M::land ? l && r : op == M::lor ? l || r : op == M::lxor ? l != r : !r;
        });
    } else if (kind == Kind::f32) {
        walk.map<float>(a, b, out, [=](float x, float y) { return fp(op, x, y); });
    } else if (kind == Kind::f64) {
        walk.map<double>(a, b, out, [=](double x, double y) { return fp(op, x, y); });
    } else
        with_fixed(kind, [&]<class T> {
            walk.map<T>(a, b, out, [=](T x, T y) { return checked_fixed(op, x, y); });
        });
    return out;
}

V identity(M op, Kind k) {
    if (op != M::add && op != M::mul && op != M::land && op != M::lor)
        throw std::domain_error("empty fold has no identity");
    auto out = allocate(form(k), {});
    const bool one = op == M::mul || op == M::land;
    if (k == Kind::flag && logical(op))
        return flag(one);
    if (logical(op))
        throw std::invalid_argument("logical fold requires flags");
    if (k == Kind::f32)
        out.write<Singles>()[0] = one ? 1.f : 0.f;
    else if (k == Kind::f64)
        out.write<Doubles>()[0] = one ? 1. : 0.;
    else if (fixed(k))
        with_fixed(k, [&]<class T> { out.write<std::vector<T>>()[0] = static_cast<T>(one); });
    else if (exact(k))
        out.write<Numbers>()[0] = Exact(one);
    else
        throw std::invalid_argument("numeric fold requires numbers");
    return out;
}

#define MATH_NATIVE(name, op)                                                                                \
    HAP_ENTRY P hp_##name(P a, P b, P, Site s) {                                                            \
        return result(s, [&] { return math(M::op, a, *b, s); });                                             \
    }
MATH_NATIVE(add, add)
MATH_NATIVE(sub, sub)
MATH_NATIVE(mul, mul)
MATH_NATIVE(div, div)
MATH_NATIVE(min, min)
MATH_NATIVE(max, max)
MATH_NATIVE(residue, residue)
MATH_NATIVE(factorial, factorial)
MATH_NATIVE(choose, choose)
MATH_NATIVE(power, power)
MATH_NATIVE(logbase, logbase)
MATH_NATIVE(neg, negate)
MATH_NATIVE(sign, sign)
MATH_NATIVE(recip, reciprocal)
MATH_NATIVE(abs, absolute)
MATH_NATIVE(root, root)
MATH_NATIVE(floor, floor)
MATH_NATIVE(ceil, ceiling)
MATH_NATIVE(exp, exp)
MATH_NATIVE(log, log)
MATH_NATIVE(equal, equal)
MATH_NATIVE(ne, ne)
MATH_NATIVE(lt, lt)
MATH_NATIVE(le, le)
MATH_NATIVE(gt, gt)
MATH_NATIVE(ge, ge)
MATH_NATIVE(and, land)
MATH_NATIVE(or, lor)
MATH_NATIVE(xor, lxor)
MATH_NATIVE(not, lnot)
MATH_NATIVE(band, band)
MATH_NATIVE(bor, bor)
MATH_NATIVE(bxor, bxor)
MATH_NATIVE(bnot, bnot)
#undef MATH_NATIVE

namespace {
P quotient(P a, P b, Site division, Site rounding, bool ceiling) {
    if (a->kind == Kind::integer && b->kind == Kind::integer && !a->form && !b->form && a->scalar() &&
        b->scalar()) {
        const auto& x = a->get<Numbers>()[0].n;
        const auto& y = b->get<Numbers>()[0].n;
        if (!y.zero())
            return result(division, [&] {
                auto [q, r] = divide(x, y);
                if (!r.zero() && (x.neg() == y.neg()) == ceiling)
                    q = q + (ceiling ? 1 : -1);
                return stored(Kind::integer, Numbers{Exact(std::move(q))});
            });
    }
    auto ratio = hp_div(a, b, nullptr, division);
    return (ceiling ? hp_ceil : hp_floor)(nullptr, ratio, nullptr, rounding);
}
} // namespace
HAP_ENTRY P hp_floor_ratio(P a, P b, Site division, Site rounding) {
    return quotient(a, b, division, rounding, false);
}
HAP_ENTRY P hp_ceil_ratio(P a, P b, Site division, Site rounding) {
    return quotient(a, b, division, rounding, true);
}
} // namespace hap::rt
