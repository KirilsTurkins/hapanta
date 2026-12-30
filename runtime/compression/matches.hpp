#pragma once
#include "compression/stream.hpp"

namespace hap::rt::compression {
// A single candidate per four-byte prefix bounds work on noisy inputs.
// Positions count from the start of the supplied history.
struct Match {
    unsigned literals, length, distance;
};
class Matches {
    View prefix, input;
    std::vector<size_t> last;
    size_t window;
    char at(size_t i) const {
        return i < prefix.size() ? prefix[i] : input[i - prefix.size()];
    }
    size_t insert(size_t i) {
        unsigned key = 0;
        for (unsigned j = 0; j < 4; ++j)
            key = (key << 8) | octet(at(i + j));
        auto& slot = last[(key * 2654435761u) >> 16];
        auto prev = slot;
        slot = i;
        return prev;
    }

  public:
    Matches(View data, View dictionary, size_t size)
        : prefix(dictionary), input(data), last(65536, SIZE_MAX), window(size) {
        for (size_t i = prefix.size() - std::min(prefix.size(), window);
             i < prefix.size() && i + 4 <= prefix.size() + input.size(); ++i)
            insert(i);
    }
    std::vector<Match> scan(size_t start, size_t length, unsigned minimum) {
        std::vector<Match> result;
        size_t pos = start + prefix.size(), end = pos + length, anchor = pos;
        while (pos + minimum <= end) {
            auto prev = insert(pos);
            if (prev >= pos || pos - prev > window) {
                ++pos;
                continue;
            }
            unsigned n = 0;
            while (pos + n < end && at(pos + n) == at(prev + n))
                ++n;
            if (n < minimum) {
                ++pos;
                continue;
            }
            result.push_back({unsigned(pos - anchor), n, unsigned(pos - prev)});
            pos += n;
            anchor = pos;
            if (pos + 3 <= end)
                insert(pos - 1);
        }
        if (end > anchor)
            result.push_back({unsigned(end - anchor), 0, 0});
        return result;
    }
};
} // namespace hap::rt::compression
