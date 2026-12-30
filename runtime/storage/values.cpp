#include "storage/values.hpp"
#include "core/fixed.hpp"
#include "standard/data/unicode.hpp"

#include <cmath>
#include <set>

namespace hap::rt::lib::db::local {
Value parameter(const V& x) {
    if (x.kind == Kind::unit)
        return {};
    if (x.kind == Kind::u8 && x.shape.size() == 1) {
        auto raw = octet_view(x);
        return Blob(raw.begin(), raw.end());
    }
    check(x.scalar() && !x.form, "bindingFailed");
    if (x.kind == Kind::text)
        return string(x);
    if (x.kind == Kind::flag)
        return int64_t(truth(x));
    if (x.kind == Kind::integer || fixed(x.kind)) {
        int64_t value;
        check((fixed(x.kind) ? fixed_integer(x) : whole(x)).fits_signed(value), "bindingFailed");
        return value;
    }
    if (floating(x.kind)) {
        double n = x.kind == Kind::f64 ? x.get<Doubles>()[0] : x.get<Singles>()[0];
        check(std::isfinite(n), "bindingFailed");
        return n;
    }
    throw Error("bindingFailed");
}
V hapanta(const Value& x) {
    switch (x.index()) {
    case 0:
        return unit();
    case 1:
        return integer(std::get<int64_t>(x));
    case 2:
        return stored(Kind::f64, Doubles{std::get<double>(x)});
    case 3:
        return text(std::get<std::string>(x));
    case 4: {
        auto& raw = std::get<Blob>(x);
        return bytes({reinterpret_cast<const char*>(raw.data()), raw.size()});
    }
    }
    throw Error("bindingFailed");
}
Row project(const Row& source, const Positions& indices) {
    Row result;
    result.reserve(indices.size());
    for (auto i : indices)
        result.push_back(source.at(i));
    return result;
}
int64_t number(const Value& x) {
    if (auto* p = std::get_if<int64_t>(&x))
        return *p;
    throw Error("bindingFailed");
}
namespace {
double real(const Value& x) {
    if (auto* p = std::get_if<double>(&x))
        return *p;
    return static_cast<double>(number(x));
}
int mixed(int64_t a, double b) {
    if (b >= 0x1p63)
        return -1;
    if (b < -0x1p63)
        return 1;
    auto truncated = static_cast<int64_t>(b);
    if (a != truncated)
        return a < truncated ? -1 : 1;
    if (static_cast<double>(truncated) == b)
        return 0;
    return b > 0 ? -1 : 1;
}
} // namespace
int compare(const Value& a, const Value& b) {
    if (a.index() == b.index())
        return a == b ? 0 : a < b ? -1 : 1;
    if (a.index() == 1 && b.index() == 2)
        return mixed(number(a), std::get<double>(b));
    if (a.index() == 2 && b.index() == 1)
        return -mixed(number(b), std::get<double>(a));
    throw Error("bindingFailed");
}
Value arithmetic(const Value& a, const Value& b, char op) {
    if (null(a) || null(b))
        return {};
    if (a.index() == 2 || b.index() == 2) {
        auto x = real(a), y = real(b);
        check(op != '/' || y != 0, "divisionByZero");
        auto r = op == '+' ? x + y : op == '-' ? x - y : op == '*' ? x * y : x / y;
        check(std::isfinite(r), "overflow");
        return r;
    }
    auto x = number(a), y = number(b);
    if (op == '/') {
        check(y != 0, "divisionByZero");
        check(x != INT64_MIN || y != -1, "overflow");
        return x / y;
    }
    if (op == '+') {
        check(y >= 0 ? x <= INT64_MAX - y : x >= INT64_MIN - y, "overflow");
        return x + y;
    }
    if (op == '-') {
        check(y >= 0 ? x >= INT64_MIN + y : x <= INT64_MAX + y, "overflow");
        return x - y;
    }
    if (!x || !y)
        return int64_t{};
    check(x > 0 ? (y > 0 ? x <= INT64_MAX / y : y >= INT64_MIN / x)
                : (y > 0 ? x >= INT64_MIN / y : x >= INT64_MAX / y),
          "overflow");
    return x * y;
}
void Layout::validate() {
    check(!name.empty() && !columns.empty() && columns.size() <= 1024);
    std::set<std::string> seen;
    for (auto& c : columns)
        check(!c.name.empty() && seen.insert(c.name).second);
    seen.clear();
    bool primary = false;
    for (auto& key : keys) {
        auto parts = positions(key.names);
        check(seen.insert(key.name).second);
        if (!key.primary)
            continue;
        check(!primary && key.unique);
        primary = true;
        for (auto i : parts)
            columns[i].required = true;
    }
    for (auto& ref : relations) {
        (void)positions(ref.fields);
        check(ref.fields.size() == ref.target.size());
    }
}
size_t Layout::position(const std::string& field) const {
    for (size_t i = 0; i < columns.size(); ++i)
        if (columns[i].name == field)
            return i;
    throw Error("unknownColumn");
}
Positions Layout::positions(const Strings& fields) const {
    check(!fields.empty() && fields.size() <= columns.size());
    Positions result;
    for (auto& field : fields) {
        auto i = position(field);
        check(std::find(result.begin(), result.end(), i) == result.end());
        result.push_back(i);
    }
    return result;
}
void Layout::conform(Row& row) const {
    check(row.size() == columns.size(), "bindingFailed");
    for (size_t i = 0; i < columns.size(); ++i) {
        const auto& c = columns[i];
        if (null(row[i])) {
            check(!c.required, "constraint");
            continue;
        }
        if (row[i].index() == 1 && c.type == Type::real)
            row[i] = real(row[i]);
        check(row[i].index() == static_cast<size_t>(c.type), "bindingFailed");
        if (auto* str = std::get_if<std::string>(&row[i]))
            check(str->find('\0') == str->npos && invalid_utf8(*str) == str->npos, "bindingFailed");
    }
}
} // namespace hap::rt::lib::db::local
