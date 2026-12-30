#pragma once

#include "object/image.hpp"

namespace hap::x64 {
inline std::string compact_lanes(bool fp64) {
    // Each mask selects a row of eight byte-sized dword indices.
    // Double elements travel as adjacent pairs of dwords.
    obj::Bytes table;
    const unsigned lanes = fp64 ? 4 : 8;
    for (unsigned mask = 0; mask < (1u << lanes); ++mask) {
        for (unsigned i = 0; i < lanes; ++i)
            if (mask & (1u << i)) {
                if (fp64) {
                    table.push_back(static_cast<uint8_t>(2 * i));
                    table.push_back(static_cast<uint8_t>(2 * i + 1));
                } else
                    table.push_back(static_cast<uint8_t>(i));
            }
        table.resize((mask + 1) * 8);
    }
    return {table.begin(), table.end()};
}
} // namespace hap::x64
