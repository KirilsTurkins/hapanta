#include "core/slice.hpp"
#include <array>
#include <algorithm>

namespace hap::rt {
namespace {
using Count = size_t (HAPANTA_CALL *)(const void*, size_t);

// The loop reads a forward window. Only the seam needs a private
// extension. Short rings can wind through the same cell many times.
template <class T> size_t circular(std::span<const T> x, size_t span, Count count) {
    if (x.empty())
        return 0;
    const auto edge = std::min(span, x.size());
    const auto inside = x.size() - edge;
    size_t total = inside ? count(x.data(), inside) : 0;
    if (edge) {
        std::array<T, 256> small;
        std::vector<T> big;
        if (edge + span > small.size())
            big.resize(edge + span);
        auto tail = big.empty() ? small.data() : big.data();
        std::copy_n(x.data() + inside, edge, tail);
        for (size_t done = 0; done < span; done += x.size())
            std::copy_n(x.data(), std::min(x.size(), span - done), tail + edge + done);
        total += count(tail, edge);
    }
    return total;
}
} // namespace

HAP_ENTRY P hp_try_cyclic_count(P, P data, Count count, Site site, uint64_t layout) {
    return at(site, [&]() -> P {
        const auto span = size_t(layout & 65535);
        const bool words = (layout & 65536) != 0;
        if (data->form || data->shape.size() != 1 || named(data->shape) ||
            data->kind != (words ? Kind::i32 : Kind::flag) || data->size() > UINT32_MAX)
            return nullptr;
        auto sum = words ? circular(elements<int32_t>(*data), span, count)
                         : circular(elements<uint8_t>(*data), span, count);
        return keep(natural((layout & 131072) ? data->size() - sum : sum));
    });
}
} // namespace hap::rt
