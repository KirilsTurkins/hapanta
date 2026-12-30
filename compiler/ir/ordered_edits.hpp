#pragma once
#include "ir/input.hpp"
#include <vector>

namespace hap::ir {
// A version is the list of updates relative to the beginning of a
// step. Transitioning back to a prefix inverts each intervening edit.
struct Edit {
    unsigned index = 0, amount = 0;
    bool subtract = false;
    bool operator==(const Edit&) const = default;
};
using Version = std::vector<Edit>;
struct Decision {
    enum class Kind { emit, below, equal };
    Kind kind = Kind::emit;
    Version version;
    unsigned a = 0, b = 0;
    unsigned yes = 0, no = 0;
    bool operator==(const Decision&) const = default;
};
struct OrderedEdits {
    static constexpr auto entry = "hp_try_ordered_edits";
    Input source, count;
    unsigned cells = 0, first = 0, stride = 0;
    // The logical result can observe either component, or both.
    enum class Output { trace, words, trace_words, words_trace };
    Output output = Output::trace;
    std::vector<unsigned> checked_indices;
    std::vector<Decision> branches;
    bool valid() const;
    bool dyad() const {
        return source.base == 2 || count.base == 2;
    }
    bool conserves() const;
    uint64_t layout() const {
        return cells | (uint64_t(first) << 16) | (uint64_t(stride) << 32) | (uint64_t(output) << 48);
    }
    std::string metadata() const {
        return source.encode() + count.encode();
    }
};
} // namespace hap::ir
