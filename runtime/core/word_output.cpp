#include "core/word_output.hpp"
#include "core/byte_output.hpp"
#include "core/fixed.hpp"

namespace hap::rt {
V word_output(Kind kind, Shape shape) {
    if (kind == Kind::u8 || kind == Kind::flag)
        return byte_output(kind, std::move(shape));
    const auto n = volume(shape);
    auto create = [&]<class T>() -> V {
        using Pool = detail::Generated<std::vector<T>>;
        if (!Pool::eligible(n))
            return stored(kind, std::vector<T>(n), std::move(shape));
        return {kind, std::move(shape), false, Pool::acquire(n)};
    };
    if (kind == Kind::f32)
        return create.operator()<float>();
    if (kind == Kind::f64)
        return create.operator()<double>();
    return with_fixed(kind, create);
}

void* writable_words(V& value) {
    if (value.kind == Kind::flag)
        return value.write<Flags>().data();
    if (value.kind == Kind::f32)
        return value.write<Singles>().data();
    if (value.kind == Kind::f64)
        return value.write<Doubles>().data();
    return with_fixed(value.kind, [&]<class T>() -> void* { return value.write<std::vector<T>>().data(); });
}
} // namespace hap::rt
