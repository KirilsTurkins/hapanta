#include "array/joins.hpp"
#include "array/array.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <type_traits>

namespace hap::rt {
namespace {
template <class Get> V join_strings(size_t n, std::string_view separator, Get get) {
    std::string out;
    if (separator.size() && n - 1 > out.max_size() / separator.size())
        return {};
    auto bytes = (n - 1) * separator.size();
    for (size_t i = 0; i < n; ++i) {
        const auto size = get(i).size();
        if (size > out.max_size() - bytes)
            return {};
        bytes += size;
    }
    out.reserve(bytes);
    for (size_t i = 0; i < n; ++i) {
        if (i && !separator.empty())
            out.append(separator);
        out.append(get(i));
    }
    return text(std::move(out));
}

V pieces(P seed, const V& data, std::optional<std::string_view> separator = {}) {
    if (data.kind != Kind::box || (seed && seed->kind != Kind::box))
        return {};
    const auto& cells = data.get<Cells>();
    const auto n = cells.size() + size_t(bool(seed));
    auto input = [&](size_t i) -> const V& {
        const auto& item = seed && !i ? *seed : cells[i - size_t(bool(seed))];
        return item.get<Cells>().front();
    };
    if (separator) {
        Bytes out;
        auto view = [&](size_t i, std::string_view& part) {
            const auto& v = input(i);
            if (v.kind != Kind::u8 || v.form || v.shape.size() != 1 || named(v.shape) ||
                !v.shape.front().variable.empty())
                return false;
            part = byte_view(v);
            return true;
        };
        auto reserve = [&](size_t size) {
            out.resize(size);
            return out.data();
        };
        if (!join_byte_parts(n, *separator, out.max_size(), view, reserve))
            return {};
        auto shape = vector_shape(out.size());
        return box(stored(Kind::u8, std::move(out), std::move(shape)));
    }
    const auto& first = input(0);
    if (first.scalar()) {
        for (size_t i = 0; i < n; ++i) {
            const auto& v = input(i);
            if (v.kind != Kind::text || !v.scalar() || v.form)
                return {};
        }
        auto out = join_strings(n, {}, [&](size_t i) -> const std::string& { return string(input(i)); });
        return out.payload ? box(std::move(out)) : V{};
    }
    // Array concatenation preserves the leading label and every inner
    // dimension. Other prototypes or representations use the source fold.
    if (!first.payload ||
        !(fixed(first.kind) || floating(first.kind) || exact(first.kind) || first.kind == Kind::character ||
          first.kind == Kind::flag || first.kind == Kind::text))
        return {};
    Shape shape = first.shape;
    auto& len = shape.front().length;
    len = 0;
    for (size_t i = 0; i < n; ++i) {
        const auto& v = input(i);
        if (v.kind != first.kind || v.form || v.shape.size() != shape.size() ||
            v.shape.front().name != shape.front().name ||
            !std::equal(shape.begin() + 1, shape.end(), v.shape.begin() + 1) ||
            len >= unknown - v.shape.front().length || !v.payload ||
            v.payload->contents().index() != first.payload->contents().index())
            return {};
        len += v.shape.front().length;
    }
    return std::visit(
        [&](const auto& items) -> V {
            if constexpr (requires {
                              items.data();
                              items.size();
                          }) {
                using Buffer = std::decay_t<decltype(items)>;
                Buffer out;
                const auto size = volume(shape);
                if (size > out.max_size())
                    return {};
                out.reserve(size);
                for (size_t i = 0; i < n; ++i) {
                    const auto& part = input(i).get<Buffer>();
                    out.insert(out.end(), part.begin(), part.end());
                }
                return box(stored(first.kind, std::move(out), std::move(shape)));
            } else
                return {};
        },
        first.payload->contents());
}
} // namespace

V join_sequence(P seed, const V& data, const V& options, std::string_view plan) {
    if (data.form || data.shape.size() != 1 || !data.size() || (seed && (!seed->scalar() || seed->form)) ||
        (!seed && data.size() == 1))
        return {};
    if (plan == "boxed")
        return pieces(seed, data);
    if (plan.starts_with("bytes:"))
        return pieces(seed, data, plan.substr(6));
    if (data.kind != Kind::text || (seed && seed->kind != Kind::text))
        return {};
    std::string_view separator;
    if (plan.starts_with("text:"))
        separator = plan.substr(5);
    else if (plan.starts_with("field:")) {
        const auto& fn = options.get<Fields>().at("verb");
        const auto& env = fn.get<Closure>()->rules.at(0).env;
        // A certified captured separator has exactly one field.
        P delimiter = nullptr;
        if (env.kind == Kind::any && env.payload) {
            const auto& slots = env.get<Cells>();
            if (slots.size() == 1)
                delimiter = &slots.front();
        } else if (env.kind == Kind::record) {
            auto& fields = env.get<Fields>();
            auto it = fields.find(plan.substr(6));
            if (it != fields.end())
                delimiter = &it->second;
        }
        if (!delimiter || delimiter->form || delimiter->kind != Kind::text || !delimiter->scalar())
            return {};
        separator = string(*delimiter);
    }
    const auto& words = data.get<Strings>();
    return join_strings(words.size() + size_t(bool(seed)), separator, [&](size_t i) -> const std::string& {
        return seed && !i ? string(*seed) : words[i - size_t(bool(seed))];
    });
}
} // namespace hap::rt
