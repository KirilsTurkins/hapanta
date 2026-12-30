#include "core/exact.hpp"

#include <algorithm>
#include <cassert>
#include "core/wide.hpp"
#include <numeric>
#include <bit>
#include <charconv>
#include <cstring>
#include <stdexcept>

namespace hap::rt {
Integer::Integer(int64_t n) : low(n < 0 ? 0 - uint64_t(n) : uint64_t(n)), negative(n < 0) {}
// These destinations are filled by the caller before publication.
// Allocate first so a failed growth leaves the old digits intact.
void Integer::allocate_high(size_t count) {
    assert(!used && count);
    high = std::make_unique_for_overwrite<uint32_t[]>(count);
    used = count;
}
void Integer::copy_high(const Integer& x, size_t capacity) {
    assert(capacity >= x.used);
    auto words = std::make_unique_for_overwrite<uint32_t[]>(capacity);
    if (x.used)
        std::memcpy(words.get(), x.high.get(), x.used * sizeof(uint32_t));
    high = std::move(words);
    used = x.used;
}
Integer Integer::natural(uint64_t n) {
    Integer a;
    a.low = n;
    return a;
}
Integer Integer::words(uint64_t bottom, uint64_t middle, uint64_t top) {
    auto x = natural(bottom);
    if (middle || top) {
        x.allocate_high(top ? 4 : 2);
        x.high[0] = static_cast<uint32_t>(middle);
        x.high[1] = static_cast<uint32_t>(middle >> 32);
        if (top) {
            x.high[2] = static_cast<uint32_t>(top);
            x.high[3] = static_cast<uint32_t>(top >> 32);
        }
        x.trim();
    }
    return x;
}
size_t Integer::length() const {
    return !used ? (low >> 32 ? 2 : low ? 1 : 0) : used + 2;
}
size_t Integer::bits() const {
    if (!used)
        return std::bit_width(low);
    return 32 * (used + 1) + std::bit_width(high[used - 1]);
}
uint64_t Integer::extract(size_t offset, unsigned count) const {
    // At most three adjacent 32-bit words. Shift the final word only
    // when the field straddles the high end of the first pair.
    const auto i = offset / 32, shift = offset % 32;
    uint64_t v = uint64_t{digit(i)} | (uint64_t{digit(i + 1)} << 32);
    v >>= shift;
    if (count + shift > 64)
        v |= uint64_t{digit(i + 2)} << (64 - shift);
    return count == 64 ? v : v & ((uint64_t{1} << count) - 1);
}
uint32_t Integer::digit(size_t i) const {
    if (i < 2)
        return static_cast<uint32_t>(low >> (i * 32));
    return i - 2 < used ? high[i - 2] : 0;
}
void Integer::put(size_t i, uint32_t x) {
    if (i < 2) {
        const auto shift = i * 32;
        low = (low & ~(uint64_t{UINT32_MAX} << shift)) | (uint64_t{x} << shift);
    } else {
        assert(i - 2 < used);
        high[i - 2] = x;
    }
}
void Integer::trim() {
    size_t n = used;
    while (n && !high[n - 1])
        --n;
    if (!n) {
        high.reset();
        if (!low)
            negative = false;
    } else if (used >= 4096 && n < used / 4) {
        // Nearly equal large operands can cancel down to a few words.
        used = n;
        copy_high(*this, n);
    }
    used = n;
}
int Integer::compare(const Integer& x, const Integer& y) {
    if (x.used != y.used)
        return x.used < y.used ? -1 : 1;
    for (size_t i = x.used; i-- > 0;)
        if (x.high[i] != y.high[i])
            return x.high[i] < y.high[i] ? -1 : 1;
    return (x.low > y.low) - (x.low < y.low);
}
Integer Integer::abs() const {
    auto x = *this;
    x.negative = false;
    return x;
}
Integer Integer::operator-() const {
    auto x = *this;
    x.negative = !negative && !zero();
    return x;
}
std::strong_ordering operator<=>(const Integer& x, const Integer& y) {
    if (x.negative != y.negative)
        return y.neg() <=> x.neg();
    const auto cmp = Integer::compare(x, y);
    return x.negative ? 0 <=> cmp : cmp <=> 0;
}
Integer Integer::plus(const Integer& x, const Integer& y) {
    if (!x.used && !y.used && x.low <= UINT64_MAX - y.low)
        return natural(x.low + y.low);
    Integer result;
    uint64_t carry = 0;
    const auto count = std::max(x.length(), y.length());
    if (count > 1)
        result.allocate_high(count - 1);
    for (size_t i = 0; i < count; ++i) {
        carry += uint64_t(x.digit(i)) + y.digit(i);
        result.put(i, static_cast<uint32_t>(carry));
        carry >>= 32;
    }
    result.put(count, static_cast<uint32_t>(carry));
    result.trim();
    return result;
}
Integer Integer::minus(const Integer& x, const Integer& y) {
    if (!x.used)
        return natural(x.low - y.low);
    Integer out;
    uint64_t borrow = 0;
    out.allocate_high(x.used);
    for (size_t i = 0; i < x.length(); ++i) {
        const auto part = uint64_t(x.digit(i)) - y.digit(i) - borrow;
        out.put(i, static_cast<uint32_t>(part));
        borrow = part >> 63;
    }
    out.trim();
    return out;
}
Integer operator+(const Integer& x, const Integer& y) {
    if (x.negative == y.negative) {
        auto z = Integer::plus(x, y);
        z.negative = x.negative;
        return z;
    }
    const bool bigger = Integer::compare(x, y) >= 0;
    auto z = bigger ? Integer::minus(x, y) : Integer::minus(y, x);
    z.negative = !z.zero() && (bigger ? x.negative : y.negative);
    return z;
}
Integer operator-(const Integer& x, const Integer& y) {
    return x + -y;
}
Integer operator*(const Integer& x, const Integer& y) {
    if (x.zero() || y.zero())
        return {};
    if (x.one())
        return y;
    if (y.one())
        return x;
    if (!x.used && !y.used) {
        uint64_t high;
        auto low = wide::multiply(x.low, y.low, &high);
        auto z = Integer::words(low, high, 0);
        z.negative = x.negative != y.negative;
        return z;
    }
    return Integer::wide_product(x, y);
}
// The previous remainder is strictly less than the divisor, so the
// 128/64 quotient of each step fits in one word.
uint64_t Integer::divide_word(uint64_t d) {
    uint64_t rem = 0;
    size_t i = used;
    if (i % 2) {
        const auto digit = high[--i];
        rem = digit % d;
        high[i] = static_cast<uint32_t>(digit / d);
    }
    while (i) {
        i -= 2;
        uint64_t term;
        std::memcpy(&term, high.get() + i, sizeof(term));
        term = wide::divide(rem, term, d, &rem);
        std::memcpy(high.get() + i, &term, sizeof(term));
    }
    low = wide::divide(rem, low, d, &rem);
    trim();
    return rem;
}
// Normalized base-2^32 long division (Knuth, Algorithm D). The
// divisor has at least three digits and its top bit is made one. Estimate
// each quotient digit with the top two dividend digits, check the next
// digit and correct an overestimate by adding the divisor back once.
void Integer::divide_words(const Integer& x, const Integer& y, Integer& q, Integer& r) {
    constexpr uint64_t base = uint64_t{1} << 32;
    const auto m = x.length(), n = y.length();
    const auto shift = std::countl_zero(y.digit(n - 1));
    std::vector<uint32_t> u(m + 1), v(n + 1);
    auto normalize = [shift](const Integer& src, std::vector<uint32_t>& dst) {
        uint64_t carry = 0;
        for (size_t j = 0; j + 1 < dst.size(); ++j) {
            carry |= uint64_t(src.digit(j)) << shift;
            dst[j] = static_cast<uint32_t>(carry);
            carry >>= 32;
        }
        dst.back() = static_cast<uint32_t>(carry);
    };
    normalize(x, u);
    normalize(y, v);
    if (m - n > 1)
        q.allocate_high(m - n - 1);
    r.allocate_high(n - 2);
    for (size_t j = m - n + 1; j-- > 0;) {
        const auto top = (uint64_t(u[j + n]) << 32) | u[j + n - 1];
        const bool full = u[j + n] == v[n - 1];
        uint64_t digit = full ? base - 1 : top / v[n - 1];
        uint64_t rem = top - digit * v[n - 1];
        while (rem < base && digit * v[n - 2] > (rem << 32) + u[j + n - 2]) {
            --digit;
            rem += v[n - 1];
        }
        uint64_t debt = 0;
        for (size_t i = 0; i < n; ++i) {
            const auto part = digit * v[i] + debt;
            const auto lo = static_cast<uint32_t>(part);
            debt = (part >> 32) + (u[j + i] < lo);
            u[j + i] -= lo;
        }
        const bool borrow = u[j + n] < debt;
        u[j + n] -= static_cast<uint32_t>(debt);
        if (borrow) {
            --digit;
            uint64_t carry = 0;
            for (size_t i = 0; i < n; ++i) {
                carry += uint64_t(u[j + i]) + v[i];
                u[j + i] = static_cast<uint32_t>(carry);
                carry >>= 32;
            }
            u[j + n] += static_cast<uint32_t>(carry);
        }
        q.put(j, static_cast<uint32_t>(digit));
    }
    for (size_t j = 0; j < n; ++j) {
        const auto pair = (uint64_t(u[j + 1]) << 32) | u[j];
        r.put(j, static_cast<uint32_t>(pair >> shift));
    }
    q.trim();
    r.trim();
}
// Quotient truncates toward zero. Residue and floor apply their own sign rule.
std::pair<Integer, Integer> divide(const Integer& x, const Integer& y) {
    if (y.zero())
        throw std::domain_error("division by zero");
    Integer q, r;
    if (!x.used && !y.used) {
        q.low = x.low / y.low;
        r.low = x.low % y.low;
    } else if (Integer::compare(x, y) < 0) {
        r = x;
    } else if (!y.used) {
        q = x.abs();
        r.low = q.divide_word(y.low);
    } else
        Integer::divide_words(x, y, q, r);
    q.negative = !q.zero() && x.negative != y.negative;
    r.negative = !r.zero() && x.negative;
    return {std::move(q), std::move(r)};
}
int64_t Integer::signed64() const {
    int64_t value;
    if (!fits_signed(value))
        throw std::overflow_error("integer out of range");
    return value;
}
uint64_t Integer::unsigned64() const {
    if (used || negative)
        throw std::overflow_error("expected a nonnegative machine integer");
    return low;
}
namespace {
constexpr uint64_t decimal_group = 10000000000000000000ULL;
}
void Integer::append_group(uint64_t factor, uint64_t group, size_t& capacity) {
    auto step = [&](uint64_t value) {
        uint64_t carry;
        auto product = wide::multiply(value, factor, &carry);
        carry += wide::add(0, product, group, &product);
        group = carry;
        return product;
    };
    low = step(low);
    if (!used && !group)
        return;
    // At most a pad digit and a two-digit carry. A positive factor
    // cannot shrink a nonzero magnitude back into the low word.
    size_t n = used;
    const size_t need = n + (n % 2) + 2;
    if (need > capacity) {
        capacity = std::max(need, capacity * 2);
        copy_high(*this, capacity);
    }
    if (n % 2)
        high[n++] = 0;
    for (size_t i = 0; i < n; i += 2) {
        uint64_t value;
        std::memcpy(&value, high.get() + i, sizeof(value));
        value = step(value);
        std::memcpy(high.get() + i, &value, sizeof(value));
    }
    if (group) {
        high[n++] = static_cast<uint32_t>(group);
        if (group >> 32)
            high[n++] = static_cast<uint32_t>(group >> 32);
    } else if (!high[n - 1])
        --n;
    used = n;
}
// Decode bounded digits without materializing an Exact numerator and
// denominator per element. Group as many digits as fit a machine word,
// then append that whole word to the running arbitrary-precision value.
bool Integer::decode_bytes(std::string_view digits, unsigned base, unsigned offset, Integer& result) {
    if (base < 2 || base > 256 || offset > 255)
        return false;
    Integer out;
    size_t capacity = 0;
    uint64_t group = 0, factor = 1;
    const auto limit = UINT64_MAX / base;
    for (unsigned char byte : digits) {
        const auto digit = unsigned(byte) - offset;
        if (digit >= base)
            return false;
        if (factor > limit) {
            out.append_group(factor, group, capacity);
            group = 0;
            factor = 1;
        }
        group = group * base + digit;
        factor *= base;
    }
    if (out.zero())
        out.low = group;
    else
        out.append_group(factor, group, capacity);
    result = std::move(out);
    return true;
}

Integer Integer::parse(std::string_view text) {
    const bool neg = text.starts_with('-');
    if (neg)
        text.remove_prefix(1);
    const bool hex = text.starts_with("0x");
    if (hex)
        text.remove_prefix(2);
    if (text.empty())
        throw std::invalid_argument("missing digits");
    Integer out;
    const int base = hex ? 16 : 10;
    auto first = text.data(), end = first + text.size();
    auto [finish, error] = std::from_chars(first, end, out.low, base);
    if (finish != end || (error != std::errc{} && error != std::errc::result_out_of_range))
        throw std::invalid_argument("invalid integer");
    if (error == std::errc::result_out_of_range) {
        out.low = 0;
        while (*first == '0')
            ++first;
        const auto digits = size_t(end - first);
        if (hex) {
            // Hexadecimal groups line up with the stored digits.
            out.allocate_high((digits - 1) / 8 - 1);
            for (size_t i = 0; end != first; ++i) {
                auto p = end - std::min<ptrdiff_t>(8, end - first);
                uint32_t group = 0;
                std::from_chars(p, end, group, 16);
                out.put(i, group);
                end = p;
            }
            out.trim();
        } else {
            constexpr size_t width = 19;
            const auto length = 1 + (digits - 1) % width;
            std::from_chars(first, first + length, out.low);
            first += length;
            size_t capacity = 2 * ((digits - 1) / width);
            out.high = std::make_unique_for_overwrite<uint32_t[]>(capacity);
            while (first != end) {
                uint64_t group = 0;
                std::from_chars(first, first + width, group);
                out.append_group(decimal_group, group, capacity);
                first += width;
            }
        }
    }
    out.negative = neg && !out.zero();
    return out;
}
std::string Integer::str() const {
    char buffer[21];
    if (!used) {
        buffer[0] = '-';
        auto end = std::to_chars(buffer + negative, buffer + sizeof(buffer), low).ptr;
        return {buffer, end};
    }
    // Three bits always fit in one decimal digit. Fill the output
    // backwards so formatting needs no second vector of remainders.
    std::string result((bits() + 2) / 3 + negative, '0');
    auto at = result.size();
    auto digits = [&](uint64_t group) {
        auto n = size_t(std::to_chars(buffer, buffer + sizeof(buffer), group).ptr - buffer);
        std::memcpy(result.data() + at - n, buffer, n);
        return n;
    };
    auto x = abs();
    while (x.used) {
        digits(x.divide_word(decimal_group));
        at -= 19;
    }
    at -= digits(x.low);
    if (negative)
        result[--at] = '-';
    result.erase(0, at);
    return result;
}

Integer common_factor(const Integer& a, const Integer& b) {
    if (!a.used && !b.used)
        return Integer::natural(std::gcd(a.low, b.low));
    if (a.one() || b.one())
        return Integer(1);
    Integer x = a.abs(), y = b.abs();
    while (y.used) {
        auto r = divide(x, y).second;
        x = std::move(y);
        y = std::move(r);
    }
    if (y.zero())
        return x;
    const auto residue = !x.used ? x.low : divide(x, y).second.low;
    return Integer::natural(std::gcd(residue, y.low));
}

namespace {
// Only pass a relatively prime numerator and denominator here.
Exact reduced(Integer n, Integer d) {
    if (n.zero())
        return {};
    if (d.neg()) {
        n = -n;
        d = -d;
    }
    Exact value(std::move(n));
    value.d = std::move(d);
    return value;
}
void cancel(Integer& x, Integer& y) {
    if (x.one() || y.one())
        return;
    auto g = common_factor(x, y);
    if (!g.one()) {
        x = divide(x, g).first;
        y = divide(y, g).first;
    }
}
} // namespace

Exact::Exact(Integer a, Integer b) {
    if (b.zero())
        throw std::domain_error("division by zero");
    if (a.zero())
        return;
    if (b.neg()) {
        a.negative = !a.negative;
        b.negative = false;
    }
    if (b.one()) {
        n = std::move(a);
        return;
    }
    if (!a.used && !b.used) {
        const auto g = std::gcd(a.low, b.low);
        n.low = a.low / g;
        n.negative = a.negative;
        d.low = b.low / g;
        return;
    }
    cancel(a, b);
    n = std::move(a);
    d = std::move(b);
}
std::strong_ordering operator<=>(const Exact& a, const Exact& b) {
    if (a.d == b.d)
        return a.n <=> b.n;
    return a.n * b.d <=> b.n * a.d;
}
Exact operator+(const Exact& a, const Exact& b) {
    if (a.d.one()) {
        if (b.d.one())
            return Exact(a.n + b.n);
        return reduced(a.n * b.d + b.n, b.d);
    }
    if (b.d.one())
        return reduced(a.n + b.n * a.d, a.d);
    if (a.d == b.d)
        return {a.n + b.n, a.d};
    // With a common denominator factor g, only g can divide the new
    // numerator. Avoid forming an unreduced product of two denominators.
    auto g = common_factor(a.d, b.d);
    if (g.one())
        return reduced(a.n * b.d + b.n * a.d, a.d * b.d);
    auto left = divide(a.d, g).first, right = divide(b.d, g).first;
    auto n = a.n * right + b.n * left;
    if (n.zero())
        return {};
    cancel(n, g);
    return reduced(std::move(n), left * right * g);
}
Exact operator-(const Exact& a, const Exact& b) {
    if (a.d.one() && b.d.one())
        return Exact(a.n - b.n);
    return a + -b;
}
Exact operator*(const Exact& a, const Exact& b) {
    if (a.d.one() && b.d.one())
        return Exact(a.n * b.n);
    if (a.n.zero() || b.n.zero())
        return {};
    Integer x = a.n, y = b.n, u = a.d, v = b.d;
    cancel(x, v);
    cancel(y, u);
    return reduced(x * y, u * v);
}
Exact operator/(const Exact& a, const Exact& b) {
    if (a.d.one() && b.d.one())
        return {a.n, b.n};
    if (b.n.zero())
        throw std::domain_error("division by zero");
    if (a.n.zero())
        return {};
    Integer x = a.n, y = b.n, u = a.d, v = b.d;
    cancel(x, y);
    cancel(u, v);
    return reduced(x * v, u * y);
}

Exact power(Exact x, uint64_t exponent) {
    // The numerator and denominator of a normalized value remain
    // relatively prime under the same nonnegative integral power.
    auto raise = [exponent](Integer base) {
        Integer value = 1;
        if (base.one())
            return value;
        for (auto e = exponent; e; e >>= 1) {
            if (e & 1)
                value = value * base;
            if (e > 1)
                base = base * base;
        }
        return value;
    };
    return reduced(raise(std::move(x.n)), raise(std::move(x.d)));
}
Exact Exact::parse(std::string_view text) {
    if (text.starts_with("0x") || text.starts_with("-0x"))
        return Integer::parse(text);
    const auto r = text.find('r');
    if (r != text.npos)
        return {Integer::parse(text.substr(0, r)), Integer::parse(text.substr(r + 1))};
    const auto e = text.find('e');
    int64_t scale = 0;
    if (e != text.npos) {
        scale = Integer::parse(text.substr(e + 1)).signed64();
        text = text.substr(0, e);
    }
    if (scale < -100000 || scale > 100000)
        throw std::overflow_error("decimal exponent out of range");
    auto digits = std::string(text);
    const auto dot = digits.find('.');
    if (dot != digits.npos) {
        scale -= static_cast<int64_t>(digits.size() - dot - 1);
        digits.erase(dot, 1);
    }
    Exact value(Integer::parse(digits));
    if (!scale)
        return value;
    auto factor = power(10, static_cast<uint64_t>(scale < 0 ? -scale : scale));
    return scale < 0 ? value / factor : value * factor;
}
std::string Exact::str() const {
    return d.one() ? n.str() : n.str() + "r" + d.str();
}
} // namespace hap::rt
