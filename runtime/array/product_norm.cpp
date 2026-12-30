#include "common/product_norm.hpp"
#include "core/algorithm.hpp"
#include "core/slice.hpp"

#include <algorithm>
#include <memory>

namespace hap::rt {
namespace {
bool matrix(P v) {
    return v && !v->form && v->kind == Kind::f64 && v->shape.size() == 2 && !named(v->shape);
}
size_t padded(size_t x, size_t block) {
    return (x + block - 1) & ~(block - 1);
}
const double* extend(std::unique_ptr<double[]>& storage, P x, size_t rows, size_t columns) {
    const auto m = x->shape[0].length;
    const auto n = x->shape[1].length;
    auto cells = elements<double>(*x);
    if (rows == m && columns == n)
        return cells.data();
    storage = std::make_unique<double[]>(rows * columns);
    for (size_t i = 0; i < m; ++i)
        std::copy_n(cells.data() + i * n, n, storage.get() + i * columns);
    return storage.get();
}
// The transpose makes the two vectors for a Gram dot contiguous. Each
// strip stays small even when a column is much longer than the cache.
const double* columns_of(std::unique_ptr<double[]>& storage, P x, size_t rows, size_t depth) {
    const auto m = x->shape[0].length;
    auto cells = elements<double>(*x);
    storage = std::make_unique<double[]>(rows * depth);
    for (size_t first = 0; first < m; first += 32) {
        const auto limit = std::min(first + 32, m);
        for (size_t j = 0; j < depth; ++j) {
            double* column = storage.get() + j * rows;
            for (size_t i = first; i < limit; ++i)
                column[i] = cells[i * depth + j];
        }
    }
    return storage.get();
}
uint64_t evaluate(P left, P right, norm::Code body) {
    if (!matrix(left) || !matrix(right))
        return norm::declined;
    const size_t m = left->shape[0].length, k = left->shape[1].length, n = right->shape[1].length;
    if (k != right->shape[0].length || m < 4 || !k || n < 8 || std::max({m, k, n}) > norm::max_cells)
        return norm::declined;
    const bool gram = norm::use_gram(m, k, n);
    const size_t rows = padded(m, gram ? 16 : 4), depth = gram ? k : padded(k, 8);
    const size_t columns = padded(n, gram ? 16 : 8);
    // Tiles use a fixed maximum output volume. A Gram observation can
    // cover a much larger virtual product after checking a tighter bound.
    const auto count = (rows + columns) * depth;
    if (count > norm::max_panel_cells || (!gram && (k < 8 || rows * columns > norm::max_cells)))
        return norm::declined;
    try {
        std::unique_ptr<double[]> a, b;
        auto work = std::make_unique_for_overwrite<int16_t[]>(count);
        const norm::Frame frame{gram ? columns_of(a, left, rows, depth) : extend(a, left, rows, depth),
                                extend(b, right, depth, columns),
                                work.get(),
                                work.get() + rows * depth,
                                rows,
                                depth,
                                columns,
                                gram ? norm::Layout::gram : norm::Layout::tiles};
        return body(&frame);
    } catch (const std::bad_alloc&) {
        return norm::declined;
    }
}
} // namespace
HAP_ENTRY P hp_try_product_norm(P left, P right, norm::Code body, Site site, uint64_t layout) {
    return at(site, [&]() -> P {
        const auto result = evaluate(left, right, body);
        if (result == norm::declined)
            return nullptr;
        return keep(layout == norm::as_integer ? integer(int64_t(result))
                                               : stored(Kind::f64, Doubles{double(result)}));
    });
}
} // namespace hap::rt
