#include "core/fixed.hpp"

#include <cstring>

namespace hap::rt {
namespace {
template <class T> T take(std::string_view& data) {
    if (data.size() < sizeof(T))
        throw std::logic_error("incomplete literal");
    T field;
    std::memcpy(&field, data.data(), sizeof(T));
    data.remove_prefix(sizeof(T));
    return field;
}
template <class T> V unpack(Kind kind, Shape shape, size_t count, std::string_view data) {
    if (data.size() % sizeof(T) || data.size() / sizeof(T) != count)
        throw std::logic_error("inconsistent literal size");
    std::vector<T> values(count);
    std::memcpy(values.data(), data.data(), data.size());
    return stored(kind, std::move(values), std::move(shape));
}
} // namespace
HAP_ENTRY P hp_array_literal(const char* raw, size_t size, const char* type, Site s) {
    return result(s, [&] {
        std::string_view data(raw, size);
        auto rank = take<uint8_t>(data);
        Shape shape;
        for (size_t i = 0; i < rank; ++i)
            shape.push_back({"", take<size_t>(data), {}});
        validate(shape);
        auto n = volume(shape);
        if (!rank || !n || n == unknown)
            throw std::logic_error("invalid constant dimensions");
        const auto k = kind_of(type);
        switch (k) {
        case Kind::f32:
            return unpack<float>(k, std::move(shape), n, data);
        case Kind::f64:
            return unpack<double>(k, std::move(shape), n, data);

        case Kind::flag:
            return unpack<uint8_t>(k, std::move(shape), n, data);
        case Kind::character:
            return unpack<uint32_t>(k, std::move(shape), n, data);
        case Kind::text: {
            if (n > data.size() / sizeof(size_t))
                throw std::logic_error("incomplete text array");
            Strings values;
            values.reserve(n);
            for (size_t i = 0; i < n; ++i) {
                const auto length = take<size_t>(data);
                if (length > data.size())
                    throw std::logic_error("incomplete text literal");
                values.emplace_back(data.substr(0, length));
                data.remove_prefix(length);
            }
            if (!data.empty())
                throw std::logic_error("trailing bytes in text array");
            return stored(k, std::move(values), std::move(shape));
        }
        case Kind::integer: {
            Numbers values;
            values.reserve(n);
            for (size_t i = 0; i < n; ++i)
                values.emplace_back(take<int64_t>(data));
            if (!data.empty())
                throw std::logic_error("trailing bytes in integer literal");
            return stored(k, std::move(values), std::move(shape));
        }
        default:
            if (fixed(k))
                return with_fixed(k, [&]<class T> { return unpack<T>(k, std::move(shape), n, data); });
            throw std::logic_error("unsupported packed constant");
        }
    });
}
} // namespace hap::rt
