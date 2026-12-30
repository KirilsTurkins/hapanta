#pragma once
#include "ir/input.hpp"
#include "common/order.hpp"

namespace hap::ir {
struct Order {
    static constexpr auto entry = "hp_try_order";
    OrderQuery kind = OrderQuery::distinct;
    Input data, probes, extent;
    bool reverse = false;
    bool valid() const {
        using enum OrderQuery;
        if (!data.valid() || kind > boundaries || (reverse && kind != discordance && kind != rising))
            return false;
        if (probes.valid() != (kind == first || kind == boundaries) || (kind == first && !extent.valid()))
            return false;
        return !extent.valid() || kind == first || kind == discordance || kind == rising;
    }
    bool dyad() const {
        return data.base == 2 || probes.base == 2 || extent.base == 2;
    }
    uint64_t layout() const {
        return uint64_t(kind) | (uint64_t(reverse) << 8) | (uint64_t(extent.valid()) << 9);
    }
    std::string metadata() const {
        auto info = data.encode();
        if (probes.valid())
            info += probes.encode();
        if (extent.valid())
            info += extent.encode();
        return info;
    }
};
} // namespace hap::ir
