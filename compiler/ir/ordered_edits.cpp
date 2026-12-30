#include "ir/ordered_edits.hpp"
#include <algorithm>
namespace hap::ir {
bool OrderedEdits::valid() const {
    if (!source.valid() || !count.valid() || !cells || cells > 65535 || first > 65535 || !stride ||
        stride > 65535 || output > Output::words_trace || branches.empty() || branches.size() > 128 ||
        !std::ranges::is_sorted(checked_indices) ||
        (!checked_indices.empty() && checked_indices.back() >= stride))
        return false;
    auto index = [&](unsigned x) { return std::ranges::binary_search(checked_indices, x); };
    std::vector<unsigned> costs;
    for (size_t i = 0; i < branches.size(); i++) {
        const auto& test = branches[i];
        if (test.kind > Decision::Kind::equal || test.version.size() > 32)
            return false;
        for (auto edit : test.version)
            if (!index(edit.index) || edit.amount >= stride)
                return false;
        unsigned cost = 1 + unsigned(test.version.size());
        if (test.kind == Decision::Kind::emit) {
            if (test.a > 255 || test.b || test.yes || test.no)
                return false;
        } else {
            if (test.yes >= i || test.no >= i)
                return false;
            cost += costs[test.yes] + costs[test.no];
            if (test.kind == Decision::Kind::below) {
                if (!index(test.a) || test.b >= stride)
                    return false;
            } else if (test.a >= stride || test.b > 255 || !test.version.empty())
                return false;
        }
        if (cost > 2048)
            return false;
        costs.push_back(cost);
    }
    return true;
}
bool OrderedEdits::conserves() const {
    if (cells > UINT16_MAX / UINT8_MAX)
        return false;
    for (const auto& test : branches) {
        const auto& edits = test.version;
        if (edits.size() % 2)
            return false;
        for (size_t i = 0; i < edits.size(); i += 2) {
            const auto& a = edits[i];
            const auto& b = edits[i + 1];
            if (!a.subtract || b.subtract || a.amount != b.amount)
                return false;
        }
    }
    return true;
}
} // namespace hap::ir
