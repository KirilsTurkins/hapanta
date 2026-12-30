#include "core/value.hpp"
#include "core/work.hpp"

#include <algorithm>
#include <cstring>

namespace hap::rt {
namespace {
template <class T> using Iteration = void (HAPANTA_CALL *)(size_t, const T*, T*, size_t);

// Only deterministic, total, cell-local equations can reach this ABI.
// Checkpoints alternate between one small private buffer and the output.
// A repeated state for a whole tile proves that any multiple of that
// exact interval can be omitted. Comparing bytes keeps both zero signs
// and distinct NaN encodings separate.
template <class T>
void long_iteration(Iteration<T> code, size_t steps, const T* input, T* output, size_t n) noexcept {
    constexpr size_t width = 2048 / sizeof(T);
    alignas(64) T scratch[width];
    for (size_t i = 0; i < n; i += width) {
        const auto cells = std::min(n - i, width);
        auto remaining = steps;
        const T* current = input + i;
        T* next = scratch;
        size_t batch = sizeof(T) == 4 ? 32 : 64;
        for (size_t probe = 0; remaining > batch; ++probe) {
            code(batch, current, next, cells);
            remaining -= batch;
            if (std::memcmp(current, next, cells * sizeof(T)) == 0) {
                remaining %= batch;
                break;
            }
            current = next;
            next = next == scratch ? output + i : scratch;
            // Keep the number of checkpoints logarithmic. Multiples
            // of 3 and 5 catch small non-binary periods as well.
            if (probe == 0)
                batch = 32;
            else if (probe == 1)
                batch = 96;
            else if (probe == 2)
                batch = 480;
            else
                batch *= 2;
        }
        if (remaining)
            code(remaining, current, output + i, cells);
        else if (current != output + i)
            std::copy_n(current, cells, output + i);
    }
}

template <class T, Kind K> P iterate(P amount, P input, Iteration<T> code, Site site, V* slot = nullptr) {
    return at(site, [&]() -> P {
        const auto steps = count(*amount);
        // Preserve the original value even for a count of zero. A
        // scalar map has exactly the input's form at every step.
        if (!steps || input->form)
            return keep(*input);
        if (input->kind != K)
            throw std::logic_error("inconsistent iteration input");
        auto* output = destination(K, input->shape, slot);
        const auto n = input->size();
        if (!n)
            return output;
        const auto* src = input->get<std::vector<T>>().data();
        auto* dst = output->write<std::vector<T>>().data();
        // Scale the partition by arithmetic work without multiplying
        // untrusted counts. Each worker owns whole independent cells.
        const auto grain = std::max<size_t>(256, 1 + ((1u << 20) - 1) / steps);
        work::split(n, grain, 64 / sizeof(T), [=](size_t i, size_t len) noexcept -> uint64_t {
            if (steps < 512)
                code(steps, src + i, dst + i, len);
            else
                long_iteration(code, steps, src + i, dst + i, len);
            return 0;
        });
        return output;
    });
}
} // namespace

#define ITERATE(type, kind)                                                                                  \
    HAP_ENTRY P hp_dense_iterate_##kind(P n, P b, Iteration<type> code, Site site) {                        \
        return iterate<type, Kind::kind>(n, b, code, site);                                                  \
    }                                                                                                        \
    HAP_ENTRY P hp_reuse_iterate_##kind(P n, V* b, Iteration<type> code, Site site) {                       \
        return iterate<type, Kind::kind>(n, b, code, site, b);                                               \
    }
ITERATE(float, f32)
ITERATE(double, f64)
#undef ITERATE
} // namespace hap::rt
