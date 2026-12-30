#include "common/shape.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace hap {
std::string describe(const Shape& axes) {
    if (axes.empty())
        return "";
    std::string result = "[";
    for (const auto& a : axes) {
        if (result.size() > 1)
            result += ',';
        if (!a.name.empty()) {
            result += a.name;
            if (a.length == unknown && a.variable.empty())
                continue;
            result += ':';
        }
        result += a.length != unknown ? std::to_string(a.length) : a.variable.empty() ? "·" : a.variable;
    }
    return result + ']';
}
namespace {
size_t times(size_t x, size_t y) {
    if (!x || !y)
        return 0;
    if (x == unknown || y == unknown)
        return unknown;
    if (x > (unknown - 1) / y)
        throw std::overflow_error("shape product is too large");
    return x * y;
}
} // namespace
size_t volume(const Shape& shape) {
    if (std::any_of(shape.begin(), shape.end(), [](auto& a) { return !a.length; }))
        return 0;
    size_t n = 1;
    for (auto& a : shape)
        n = times(n, a.length);
    return n;
}
size_t axis_index(const Shape& s, std::string_view name) {
    if (name.empty()) {
        if (s.empty())
            throw std::invalid_argument("expected an array");
        return 0;
    }
    if (name[0] >= '0' && name[0] <= '9') {
        size_t i = 0;
        auto [p, ec] = std::from_chars(name.data(), name.data() + name.size(), i);
        if (!named(s) && ec == std::errc{} && p == name.data() + name.size() && i < s.size())
            return i;
    } else {
        for (size_t i = 0; i < s.size(); ++i)
            if (s[i].name == name)
                return i;
    }
    throw std::invalid_argument("missing axis " + std::string(name) + " in " + describe(s));
}
void validate(const Shape& s) {
    if (s.size() > 128)
        throw std::invalid_argument("rank exceeds 128");
    for (size_t i = 0; i < s.size(); ++i) {
        if (named(s) == s[i].name.empty())
            throw std::invalid_argument("mixed positional and named axes");
        if (named(s))
            for (size_t j = 0; j < i; ++j) {
                if (s[i].name == s[j].name)
                    throw std::invalid_argument("repeated axis " + s[i].name);
            }
    }
    (void)volume(s);
}
Shape append(Shape a, const Shape& b) {
    a.insert(a.end(), b.begin(), b.end());
    validate(a);
    return a;
}
Shape contraction(const Shape& a, const Shape& b) {
    if (a.empty() || b.empty())
        throw std::invalid_argument("inner product needs two arrays");
    const auto& x = a.back();
    const auto& y = b.front();
    if (x.name != y.name || (x.length != y.length && x.length != unknown && y.length != unknown))
        throw std::invalid_argument("contraction axes do not agree " + describe(a) + " and " + describe(b));
    return append(Shape(a.begin(), a.end() - 1), Shape(b.begin() + 1, b.end()));
}
namespace {
// The smaller frame must be a subsequence of the larger one. An
// optional output fills in unknown lengths during form propagation.
// Concrete callers can check the same rule without copying any axes.
void merge_axes(const Shape& a, const Shape& b, Shape* out) {
    if (a.empty())
        return;
    auto mismatch = [&] {
        throw std::invalid_argument("frames do not agree " + describe(a) + " and " + describe(b));
    };
    if (named(a) != named(b) || (!named(a) && a.size() != b.size()))
        mismatch();
    size_t i = 0;
    for (size_t j = 0; j < b.size(); ++j) {
        const auto& axis = b[j];
        if (i == a.size() || a[i].name != axis.name)
            continue;
        const auto& left = a[i++];
        if (axis.length == unknown) {
            if (out)
                (*out)[j] = left;
        } else if (left.length != unknown && left.length != axis.length)
            mismatch();
    }
    if (i != a.size())
        mismatch();
}
} // namespace
void check_agreement(const Shape& a, const Shape& b) {
    if (a.size() > b.size())
        merge_axes(b, a, nullptr);
    else
        merge_axes(a, b, nullptr);
}
Shape agree(const Shape& a, const Shape& b) {
    if (a.size() > b.size())
        return agree(b, a);
    Shape out = b;
    merge_axes(a, b, &out);
    return out;
}
std::vector<size_t> strides(const Shape& shape) {
    std::vector<size_t> out(shape.size());
    size_t n = 1;
    for (size_t i = shape.size(); i-- > 0;) {
        out[i] = n;
        n = times(n, shape[i].length);
    }
    return out;
}
std::vector<size_t> project(const Shape& source, const Shape& frame) {
    const auto src = strides(source);
    std::vector<size_t> result(frame.size());
    size_t used = 0;
    for (size_t i = 0; i < frame.size() && used < source.size(); ++i) {
        if (frame[i].name == source[used].name)
            result[i] = src[used++];
    }
    if (used != source.size())
        throw std::logic_error("unmatched frame projection");
    return result;
}
size_t offset(size_t i, const Shape& frame, const std::vector<size_t>& stride) {
    size_t pos = 0;
    for (size_t n = frame.size(); n-- > 0 && i;) {
        const auto d = frame[n].length;
        if (!d || d == unknown)
            throw std::logic_error("no coordinate in this frame");
        pos += (i % d) * stride[n];
        i /= d;
    }
    return pos;
}
void constrain(const Axis& actual, const Axis& pat, Constraints& seen) {
    const auto n = actual.length;
    if (n == unknown)
        return;
    size_t expected = pat.length;
    if (!pat.variable.empty()) {
        if (!seen)
            seen.emplace();
        auto [it, first] = seen->try_emplace(pat.variable, n);
        if (!first)
            expected = it->second;
    }
    if (expected != unknown && expected != n) {
        const auto dim = pat.name.empty() ? "positional" : pat.name;
        const auto variable = pat.variable.empty() ? "" : " for " + pat.variable;
        throw std::invalid_argument("axis " + dim + variable + " has lengths " + std::to_string(expected) +
                                    " and " + std::to_string(n));
    }
}
} // namespace hap
