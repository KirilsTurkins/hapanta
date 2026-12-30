#pragma once

#include "common/projection.hpp"
#include "core/projection.hpp"
#include "core/work.hpp"

#include <algorithm>
#include <array>

namespace hap::rt::tile {
// A contiguous subsequence of named axes repeats as a whole over
// missing outer axes. Each of its elements repeats over missing
// inner axes. Omitted unit axes do not interrupt a contiguous run.
struct Pattern {
    size_t cells;
    size_t copies = 1;
    bool direct;
    Pattern(P input, const Projection& p, const Shape& frame, size_t total)
        : cells(input->size()), direct(cells == total) {
        if (direct)
            return;
        if (cells == 1) {
            copies = total;
            return;
        }
        size_t active = 1;
        for (size_t j = frame.size(); j-- > 0;) {
            const auto length = frame[j].length;
            if (length == 1)
                continue;
            if (p.stride[j])
                active *= length;
            else if (active == 1)
                copies *= length;
            else
                break;
        }
        // A gap between varying dimensions needs the ordinary
        // per-span projection. Never infer a stride from size alone.
        if (active != cells)
            copies = 0;
    }
};

template <class T> struct Buffer {
    static constexpr size_t capacity = projection::tile_bytes / sizeof(T);
    alignas(64) std::array<T, capacity> data;
    bool repeat = false;

    const T* get(Pattern pattern, const T* input, size_t start, size_t n) noexcept {
        if (pattern.direct)
            return input + start;
        if (repeat)
            return data.data();
        const auto count = pattern.cells, width = pattern.copies;
        const auto period = count * width;
        const size_t first = std::min(n, period);
        auto at = (start / width) % count;
        if (count == 1)
            std::fill_n(data.data(), first, input[0]);
        else if (width == 1) {
            const auto head = std::min(first, count - at);
            std::copy_n(input + at, head, data.data());
            std::copy_n(input, first - head, data.data() + head);
        } else {
            // A worker or a scratch block may start partway through
            // an element's run. Never read a full extra group at the tail.
            size_t available = width - start % width;
            for (size_t i = 0; i < first;) {
                const auto take = std::min(first - i, available);
                std::fill_n(data.data() + i, take, input[at]);
                i += take;
                if (++at == count)
                    at = 0;
                available = width;
            }
        }
        for (auto filled = first; filled < n; filled *= 2)
            std::copy_n(data.data(), std::min(filled, n - filled), data.data() + filled);
        repeat = n == capacity && (count == 1 || capacity % period == 0);
        return data.data();
    }
};

// A single generated map consumes multiple short rows. The output
// stays contiguous, and each worker needs at most two bounded buffers.
template <class T, bool triple, class Code>
bool map(P a, P b, P c, const Projection& left, const Projection& right, const T* x, const T* y, const T* z,
         T* dst, Code apply, size_t span) {
    const auto n = b->size();
    if (n < 32 * span)
        return false;
    const Pattern l(a, left, b->shape, n), r(triple ? c : b, right, b->shape, n);
    if (!l.copies || !r.copies)
        return false;
    work::split(n, (1u << 20), 64 / sizeof(T), [=](size_t first, size_t length) noexcept -> uint64_t {
        if (l.direct && r.direct) {
            if constexpr (triple)
                apply(x + first, y + first, dst + first, length, z + first);
            else
                apply(x + first, y + first, dst + first, length, n);
            return 0;
        }
        Buffer<T> lhs;
        // A two-input map always keeps its second input contiguous.
        [[maybe_unused]] std::array<Buffer<T>, size_t(triple)> rhs;
        const auto end = first + length;
        for (size_t i = first; i < end;) {
            const auto k = std::min(end - i, Buffer<T>::capacity);
            const auto* src = lhs.get(l, x, i, k);
            if constexpr (triple)
                apply(src, y + i, dst + i, k, rhs[0].get(r, z, i, k));
            else
                apply(src, y + i, dst + i, k, k);
            i += k;
        }
        return 0;
    });
    return true;
}
} // namespace hap::rt::tile
