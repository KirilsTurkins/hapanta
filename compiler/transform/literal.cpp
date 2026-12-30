#include "transform/literal.hpp"
#include "common/literal.hpp"
#include "common/unicode.hpp"

#include <bit>
#include <charconv>

namespace hap::transform {
namespace {
// Accept only rectangular nests of literal scalars. No source expressions,
// calls, conversions, or failed type checks disappear in this pass.
struct Data {
    ArrayLiteral result;
    std::optional<size_t> rank;

    bool visit(const E& x, size_t depth) {
        if (depth > 128)
            return false;
        if (x->kind == Syntax::strand || x->kind == Syntax::stack) {
            if (x->args.empty() || (rank && depth >= *rank))
                return false;
            if (depth == result.shape.size())
                result.shape.push_back({"", x->args.size(), {}});
            else if (x->args.size() != result.shape[depth].length)
                return false;
            for (const auto& item : x->args) {
                if (x->kind == Syntax::strand &&
                    (item->kind == Syntax::stack || item->kind == Syntax::strand))
                    return false;
                if (!visit(item, depth + 1))
                    return false;
            }
            return true;
        }
        if (rank && *rank != depth)
            return false;
        rank = depth;
        if (x->kind == Syntax::name && (x->text == "true" || x->text == "false")) {
            if (result.type.empty())
                result.type = "flag";
            if (result.type != "flag")
                return false;
            result.bytes.push_back(x->text == "true" ? 1 : 0);
            return true;
        }
        if (x->kind == Syntax::text || x->kind == Syntax::character) {
            const auto* kind = x->kind == Syntax::text ? "text" : "char";
            if (result.type.empty())
                result.type = kind;
            if (result.type != kind)
                return false;
            if (x->kind == Syntax::character) {
                const auto point = one_scalar(x->text);
                result.bytes.append(reinterpret_cast<const char*>(&point), sizeof(point));
                return true;
            }
            const size_t length = x->text.size();
            result.bytes.append(reinterpret_cast<const char*>(&length), sizeof(length));
            result.bytes.append(x->text);
            return true;
        }
        if (x->kind != Syntax::number)
            return false;
        Number n;
        try {
            n = number(x->text);
        } catch (const std::invalid_argument&) {
            return false;
        }
        if (result.type.empty())
            result.type = n.form;
        if (result.type != n.form)
            return false;
        if (n.form == "ℤ") {
            // Large or non-decimal integers keep the arbitrary-precision path.
            int64_t small{};
            auto end = n.exact.data() + n.exact.size();
            auto [p, ec] = std::from_chars(n.exact.data(), end, small);
            if (ec != std::errc{} || p != end)
                return false;
            n.bits = static_cast<uint64_t>(small);
        } else if (n.form == "ℚ")
            return false;
        static_assert(std::endian::native == std::endian::little);
        const size_t width = n.form == "ℤ" || n.form.ends_with("64") ? 8
                             : n.form.ends_with("32")                ? 4
                             : n.form.ends_with("16")                ? 2
                                                                     : 1;
        result.bytes.append(reinterpret_cast<const char*>(&n.bits), width);
        return true;
    }
};
} // namespace
std::string array_literal_header(const Shape& shape) {
    std::string header(1, static_cast<char>(shape.size()));
    for (const auto& a : shape)
        header.append(reinterpret_cast<const char*>(&a.length), sizeof(size_t));
    return header;
}
std::optional<ArrayLiteral> literal_array(const E& x) {
    Data d;
    if (!d.visit(x, 0) || d.result.shape.empty() || d.result.shape.size() != d.rank)
        return {};
    d.result.bytes.insert(0, array_literal_header(d.result.shape));
    return std::move(d.result);
}
} // namespace hap::transform
