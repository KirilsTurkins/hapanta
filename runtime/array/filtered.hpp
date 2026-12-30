#pragma once

#include "array/byte_query.hpp"
#include "text/utf8.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

namespace hap::rt::patterns {
// Both kernels return low bits in source order. Process a bounded block
// at a time. Only one partial piece crosses a block boundary.
struct Filter {
    std::span<const uint8_t> markers;
    ByteThreshold cut, keep;
    CompareBytes splits, retains;

    template <class Emit> void blocks(Emit emit) const {
        for (size_t i = 0; i < markers.size(); i += 64) {
            const auto n = std::min<size_t>(64, markers.size() - i);
            auto bytes = markers.data() + i;
            const auto ends = splits(&cut.level, bytes, nullptr, n);
            const auto values = retains(&keep.level, bytes, nullptr, n);
            if (!emit(i, ends, values & ~ends))
                break;
        }
    }
    size_t count() const {
        size_t n = 1;
        for (size_t i = 0; i < markers.size(); i += 64) {
            auto width = std::min<size_t>(64, markers.size() - i);
            n += std::popcount(splits(&cut.level, markers.data() + i, nullptr, width));
        }
        return n;
    }

    V lengths(bool measure) const {
        Numbers out;
        out.reserve(measure ? 2 : count());
        size_t first = 0, pending = 0;
        auto emit = [&] {
            if (!measure || out.empty() || first != pending) {
                first = pending;
                out.emplace_back(Integer::natural(pending));
            }
            pending = 0;
        };
        blocks([&](size_t, uint64_t ends, uint64_t bits) {
            while (ends) {
                const auto before = (ends - 1) & ~ends;
                pending += std::popcount(bits & before);
                bits &= ~before;
                emit();
                if (measure && out.size() == 2)
                    return false;
                ends &= ends - 1;
            }
            pending += std::popcount(bits);
            return true;
        });
        if (!measure || out.size() != 2)
            emit();
        const auto n = out.size();
        return stored(Kind::integer, std::move(out), vector_shape(n));
    }

    static void append(std::string& piece, const char* data, uint64_t bits) {
        while (bits) {
            const auto lo = std::countr_zero(bits);
            const auto hi = bits | (bits - 1);
            // hi+1 carries into the first hole, clearing the first run.
            const auto next = hi + 1;
            const auto length = std::countr_zero(next) - lo;
            piece.append(data + lo, static_cast<size_t>(length));
            bits &= next;
        }
    }
    V words(const V& data) const {
        const auto bytes = byte_view(data);
        const auto n = count();
        Strings out(n);
        size_t index = 0;
        auto valid = [&] { return invalid_utf8(out[index]) == std::string::npos; };
        blocks([&](size_t i, uint64_t ends, uint64_t bits) {
            const auto* start = bytes.data() + i;
            while (ends) {
                const auto before = (ends - 1) & ~ends;
                append(out[index], start, bits & before);
                bits &= ~before;
                if (!valid())
                    return false;
                ++index;
                ends &= ends - 1;
            }
            append(out[index], start, bits);
            return true;
        });
        if (index + 1 != n || !valid())
            return {};
        return stored(Kind::text, std::move(out), vector_shape(n));
    }
};
} // namespace hap::rt::patterns
