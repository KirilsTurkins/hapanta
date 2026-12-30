#pragma once

#include "core/value.hpp"

namespace hap::rt {
namespace detail {
V text_output(size_t length);
}

// The producer owns the entire writable range and must initialize every
// returned byte. A failed producer can decline by returning string::npos.
// It must neither publish the pointer nor read the previous contents.
template <class Fill> V generate_text(size_t capacity, Fill fill) {
    auto output = detail::text_output(capacity);
    auto& buffer = output.write<Strings>().front();
    const auto n = fill(reinterpret_cast<uint8_t*>(buffer.data()));
    if (n == std::string::npos)
        return {};
    if (n > capacity)
        throw std::logic_error("result exceeds its output buffer");
    buffer.resize(n);
    return output;
}
} // namespace hap::rt
