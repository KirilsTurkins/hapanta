#pragma once

#include "ir/recurrence.hpp"

#include <algorithm>
#include <array>
#include <optional>

namespace hap::x64::detail {
using ByteRow = std::array<uint8_t, 256>;
struct StateTable {
    ByteRow rows{};
    std::vector<ByteRow> transitions;
    bool stationary_seeds = false;
};

// Prove every (state, input) pair of a byte recurrence. A single
// possible overflow keeps the original checked instruction sequence.
inline int transition(const ir::Recurrence& k, int state, int input) {
    using S = ir::StepOp;
    std::array<int, ir::max_byte_steps> values;
    values[0] = state;
    values[1] = input;
    for (size_t i = 2; i < k.code.size(); ++i) {
        const auto& op = k.code[i];
        const auto x = values[op.a];
        const auto y = ir::step_binary(op.op) ? values[op.b] : 0;
        auto& v = values[i];
        switch (op.op) {
        case S::literal:
            v = int(op.bits);
            break;
        case S::mask:
            v = x ? 255 : 0;
            break;
        case S::promote:
            v = x;
            break;
        case S::negate:
            v = -x;
            break;
        case S::invert:
            v = x ^ (op.type == Scalar::flag ? 1 : 255);
            break;
        case S::add:
            v = x + y;
            break;
        case S::sub:
            v = x - y;
            break;
        case S::mul:
            v = x * y;
            break;
        case S::minimum:
            v = std::min(x, y);
            break;
        case S::maximum:
            v = std::max(x, y);
            break;
        case S::band:
            v = x & y;
            break;
        case S::bor:
            v = x | y;
            break;
        case S::bxor:
            v = x ^ y;
            break;
        case S::equal:
            v = x == y;
            break;
        case S::ne:
            v = x != y;
            break;
        case S::lt:
            v = x < y;
            break;
        case S::le:
            v = x <= y;
            break;
        case S::gt:
            v = x > y;
            break;
        case S::ge:
            v = x >= y;
            break;
        case S::skip:
            if (!x)
                i = op.b - 1;
            continue;
        case S::yield:
            return x;
        default:
            return -1;
        }
        if (unsigned(v) > 255)
            return -1;
    }
    return -1;
}
inline std::optional<StateTable> state_table(const ir::Recurrence& k, unsigned l1_data_bytes) {
    if (!k.byte_transition() || k.code.size() < 10 || k.code.size() > ir::max_byte_steps)
        return {};
    for (const auto& step : k.code)
        if (step.type != Scalar::none && step.type != Scalar::flag && step.type != Scalar::u8)
            return {};
    // A row of 256 words is 512 bytes. Keep the existing 8 KiB budget
    // on small or unreported caches. Admit larger automata only where
    // the transition rows fit in a quarter of the measured L1 data cache.
    constexpr unsigned row_bytes = 256 * sizeof(uint16_t);
    const auto row_limit = std::clamp(l1_data_bytes / (4 * row_bytes), 16u, 64u);
    StateTable t;
    std::array<bool, 256> stationary{}, reached{};
    auto add = [&](unsigned s, const ByteRow& row) {
        auto it = std::find(t.transitions.begin(), t.transitions.end(), row);
        t.rows[s] = uint8_t(it - t.transitions.begin());
        if (it == t.transitions.end()) {
            if (t.transitions.size() >= row_limit)
                return false;
            t.transitions.push_back(row);
        }
        return true;
    };
    for (unsigned s = 0; s < 256; ++s) {
        ByteRow row;
        for (unsigned i = 0; i < 256; ++i) {
            auto result = transition(k, s, i);
            if (result < 0)
                return {};
            row[i] = uint8_t(result);
        }
        if (std::ranges::all_of(row, [s](uint8_t v) { return v == s; }))
            stationary[s] = true;
        else {
            if (!add(s, row))
                return {};
            for (auto v : row)
                reached[v] = true;
        }
    }
    if (t.transitions.empty())
        return {};
    // An absorbing state with no incoming edge can only occur as a
    // seed. Such values often cover most of a byte's domain. Keep a
    // separate entry path instead of up to 256 identical-action rows.
    for (unsigned s = 0; s < 256; ++s)
        if (stationary[s]) {
            if (reached[s]) {
                ByteRow row;
                row.fill(uint8_t(s));
                if (!add(s, row))
                    return {};
            } else {
                t.rows[s] = 255;
                t.stationary_seeds = true;
            }
        }
    return t;
}

// From any state in a row, each input in a stable interval must yield
// one and the same value and put us back in that row. By induction the
// output for a whole matching block is a splat of that value. Equal
// rows may include several distinct seeds, so preserve the output as
// well as the next row. Intervals can wrap past 255.
struct StableInterval {
    uint8_t row, result, first;
    unsigned length;
    uint8_t ignore = 0;
    unsigned coverage() const {
        return ignore ? length * 2 : length;
    }
};
inline std::vector<StableInterval> stable_intervals(const StateTable& table) {
    std::vector<StableInterval> intervals;
    for (size_t r = 0; r < table.transitions.size(); ++r) {
        const auto& row = table.transitions[r];
        StableInterval best{static_cast<uint8_t>(r), 0, 0, 0};
        for (unsigned first = 0; first < 256; ++first) {
            const auto value = row[first];
            if (value == row[static_cast<uint8_t>(first - 1)] || table.rows[value] != r)
                continue;
            unsigned n = 1;
            while (n < 256 && row[static_cast<uint8_t>(first + n)] == value)
                ++n;
            if (n > best.length) {
                best.result = value;
                best.first = static_cast<uint8_t>(first);
                best.length = n;
            }
        }
        // A pair of intervals differing in one bit has a single range
        // after that bit is cleared. Check both preimages of every
        // accepted byte, including the state emitted at this position.
        // Each half needs at least 24 inputs to pass the coverage gate.
        if (!best.length)
            continue;
        for (unsigned bit : {32u, 64u, 128u}) {
            if (2 * bit <= best.coverage())
                continue;
            for (unsigned base = 0; base < 256; base += 2 * bit) {
                for (unsigned first = base; first < base + bit;) {
                    const auto value = row[first];
                    unsigned end = first;
                    if (table.rows[value] == r)
                        while (end < base + bit && row[end] == value && row[end + bit] == value)
                            ++end;
                    if (2 * (end - first) > best.coverage()) {
                        best = {static_cast<uint8_t>(r), value, static_cast<uint8_t>(first), end - first,
                                static_cast<uint8_t>(bit)};
                    }
                    first = std::max(first + 1, end);
                }
            }
        }
        // Avoid adding a per-block test for narrow or absorbing states.
        if (best.coverage() >= 48)
            intervals.push_back(best);
    }
    std::stable_sort(intervals.begin(), intervals.end(),
                     [](const auto& a, const auto& b) { return a.coverage() > b.coverage(); });
    if (intervals.size() > 2)
        intervals.resize(2);
    return intervals;
}
} // namespace hap::x64::detail
