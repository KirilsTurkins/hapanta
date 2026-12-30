#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace hap::x64::detail {
struct Translation {
    bool add = false;
    uint8_t amount = 0;
    uint8_t operator()(unsigned x) const {
        return static_cast<uint8_t>((add ? x : 0u) + amount);
    }
};
struct Band {
    unsigned first, length;
    Translation value;
};
struct BytePlan {
    Translation base;
    std::vector<Band> bands;
};

// Compress a total byte map to a default and a small set of disjoint
// runs. Each run either adds a constant modulo 256 or returns a constant.
// Wraparound here only describes results already checked by the front end.
inline std::optional<BytePlan> ranges(std::string_view table) {
    if (table.size() != 256)
        return {};
    auto get = [&](unsigned i) { return static_cast<uint8_t>(table[i]); };
    std::array<unsigned, 256> frequency{}, differences{};
    for (unsigned i = 0; i < 256; ++i) {
        ++frequency[get(i)];
        ++differences[static_cast<uint8_t>(get(i) - i)];
    }
    auto most = [](const auto& counts) {
        return static_cast<uint8_t>(std::max_element(counts.begin(), counts.end()) - counts.begin());
    };
    std::optional<BytePlan> best;
    for (Translation base : {Translation{false, most(frequency)}, Translation{true, most(differences)}}) {
        BytePlan p{base, {}};
        for (unsigned i = 0; i < 256 && p.bands.size() <= 6;) {
            if (get(i) == base(i)) {
                ++i;
                continue;
            }
            unsigned j = i + 1;
            const bool add = j < 256 && get(j) == static_cast<uint8_t>(get(i) + 1);
            Translation op{add, static_cast<uint8_t>(get(i) - (add ? i : 0u))};
            while (j < 256 && get(j) == op(j))
                ++j;
            p.bands.push_back({i, j - i, op});
            i = j;
        }
        if (p.bands.size() > 6 || (best && p.bands.size() >= best->bands.size()))
            continue;
        // Check the final partition independently of the cost heuristic.
        for (unsigned i = 0; i < 256; ++i) {
            auto out = p.base(i);
            for (const auto& band : p.bands)
                if (i - band.first < band.length)
                    out = band.value(i);
            if (out != get(i))
                return {};
        }
        best = std::move(p);
    }
    return best;
}
} // namespace hap::x64::detail
