#pragma once

#include "core/recycle.hpp"

namespace hap::rt {
// This is only for producers that overwrite the whole array. Never
// expose an incomplete result or read a spare buffer's prior contents.
inline V byte_output(Kind kind, Shape shape) {
    if (kind != Kind::u8 && kind != Kind::flag)
        throw std::logic_error("expected byte output");
    const auto size = volume(shape);
    if (!detail::Generated<Bytes>::eligible(size))
        return stored(kind, Bytes(size), std::move(shape));
    return {kind, std::move(shape), false, detail::Generated<Bytes>::acquire(size)};
}
} // namespace hap::rt
