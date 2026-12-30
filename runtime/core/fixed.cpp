#include "core/fixed.hpp"
#include "core/slice.hpp"

#include <bit>
#include <cstring>

namespace hap::rt {
Integer fixed_integer(const V& x, size_t i) {
    return with_fixed(x.kind, [&]<class T> { return widen(x.get<std::vector<T>>().at(i)); });
}

V fixed_scalar(Kind kind, const Integer& n) {
    return with_fixed(kind, [&]<class T> {
        auto value = [&] {
            if constexpr (std::is_signed_v<T>)
                return n.signed64();
            else
                return n.unsigned64();
        }();
        if (!std::in_range<T>(value))
            throw std::overflow_error("fixed integer overflow");
        return stored(kind, std::vector<T>{static_cast<T>(value)});
    });
}

V fixed_literal(Kind kind, uint64_t bits) {
    // The compiler has checked the range and encoded its two's-complement bits.
    return with_fixed(kind, [&]<class T> {
        using U = std::make_unsigned_t<T>;
        return stored(kind, std::vector<T>{std::bit_cast<T>(static_cast<U>(bits))});
    });
}

V widen_fixed(const V& x) {
    if (!fixed(x.kind) || x.form)
        throw std::invalid_argument("expected fixed-width integer data");
    return with_fixed(x.kind, [&]<class T> {
        const auto src = elements<T>(x);
        Numbers dest;
        dest.reserve(src.size());
        for (auto v : src)
            dest.emplace_back(widen(v));
        return stored(Kind::integer, std::move(dest), x.shape);
    });
}

V byte_vector(std::string_view input) {
    Bytes out(input.size());
    if (!input.empty())
        std::memcpy(out.data(), input.data(), input.size());
    return stored(Kind::u8, std::move(out), vector_shape(input.size()));
}
std::string_view byte_view(const V& input) {
    if (input.kind != Kind::u8 || input.form)
        throw std::invalid_argument("expected u8 data");
    const auto data = elements<uint8_t>(input);
    return data.empty() ? std::string_view{}
                        : std::string_view(reinterpret_cast<const char*>(data.data()), data.size());
}
} // namespace hap::rt
