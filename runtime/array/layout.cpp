#include "array/repeat.hpp"
#include "array/axes.hpp"
#include "core/transpose.hpp"
#include "core/columns.hpp"

#include <algorithm>
#include <numeric>
#include <type_traits>

namespace hap::rt {
namespace {
// Choose the storage representation once per array. Records and boxes
// retain their element prototype and copy the existing owning handles.
template <class F> void buffers(V& target, const V& data, F copy) {
    if (target.scalar() || data.scalar() || target.form || data.form || target.kind != data.kind)
        throw std::logic_error("array layout mismatch");
    std::visit(
        [&](const auto& source) {
            using Buffer = std::decay_t<decltype(source)>;
            if constexpr (requires { source.data(); })
                copy(target.write<Buffer>(), source);
            else
                throw std::logic_error("invalid array storage");
        },
        data.payload->contents());
}
template <class T> void reversed(T* dest, const T* src, size_t rows, size_t width) {
    if (width == 1) {
        std::reverse_copy(src, src + rows, dest);
        return;
    }
    for (size_t j = rows; j; --j) {
        std::copy_n(src + (j - 1) * width, width, dest);
        dest += width;
    }
}

} // namespace

// Input indices were normalized against one axis, in source order.
// Copy whole contiguous rows, never expand one index per nested cell.
// Preallocate once and construct strings, exact values and owning cells
// directly in their final buffer.
namespace {
template <class Index> V gather_blocks(const V& x, Shape shape, size_t axis, size_t length, Index index) {
    if (shape.empty())
        return cell(x, index(0));
    if (columnar(x))
        return transform_columns(
            x, [&](const V& v, const auto&) { return gather_blocks(v, shape, axis, length, index); });
    const auto count = volume(shape);
    if (!count)
        return allocate(element_form(x), shape);
    const auto width = x.shape[axis].length;
    const auto stride = axis + 1 == x.shape.size() ? 1 : strides(x.shape)[axis];
    const auto block = width * stride;
    return std::visit(
        [&](const auto& source) -> V {
            using Buffer = std::decay_t<decltype(source)>;
            if constexpr (requires { source.data(); }) {
                Buffer output;
                if (count > output.max_size())
                    throw std::overflow_error("array exceeds addressable size");
                output.reserve(count);
                const auto* base = source.data();
                const auto* end = base + source.size();
                if (stride == 1) {
                    for (; base != end; base += block)
                        for (size_t j = 0; j < length; ++j)
                            output.push_back(base[index(j)]);
                } else {
                    for (; base != end; base += block)
                        for (size_t j = 0; j < length; ++j) {
                            const auto* row = base + index(j) * stride;
                            output.insert(output.end(), row, row + stride);
                        }
                }
                return stored(x.kind, std::move(output), std::move(shape), x.payload->element());
            } else
                throw std::logic_error("invalid gather storage");
        },
        x.payload->contents());
}

} // namespace
V gather_axis(const V& x, Shape shape, size_t axis, std::span<const size_t> indices) {
    return gather_blocks(x, std::move(shape), axis, indices.size(), [&](size_t i) { return indices[i]; });
}
V gather_progression(const V& x, Shape shape, size_t axis, size_t start, size_t step) {
    const auto length = shape[axis].length;
    const auto width = x.shape[axis].length;
    // Signed positions and steps are encoded modulo 2^64. Validation
    // has proved each raw position lies between -width and width-1.
    return gather_blocks(x, std::move(shape), axis, length, [&](size_t i) {
        const auto raw = start + step * i;
        return raw > INT64_MAX ? raw + width : raw;
    });
}

// Copy the half-open interval [lo,hi) along one axis. A reversed slice
// counts from the end of the source and reverses only the retained rows.
V slice(const V& x, size_t axis, size_t lo, size_t hi, bool reverse) {
    auto shape = x.shape;
    const auto length = shape.at(axis).length;
    if (hi > length || lo > hi)
        throw std::out_of_range("invalid slice");
    const auto width = hi - lo;
    shape[axis] = {shape[axis].name, width, {}};
    if (x.form || length == unknown) {
        auto result = describe_value(x);
        result.shape = std::move(shape);
        return result;
    }
    if (!reverse && width == length)
        return x;
    if (columnar(x))
        return transform_columns(x, [&](const V& v, const auto&) { return slice(v, axis, lo, hi, reverse); });
    auto out = allocate(element_form(x), shape);
    if (!out.size())
        return out;
    const auto stride = strides(x.shape)[axis];
    const auto block = length * stride, retained = width * stride;
    const auto first = (reverse ? length - hi : lo) * stride;
    buffers(out, x, [&](auto& dst, const auto& src) {
        for (size_t i = 0, pos = 0; i < src.size(); i += block, pos += retained) {
            if (reverse)
                reversed(dst.data() + pos, src.data() + i + first, width, stride);
            else
                std::copy_n(src.data() + i + first, retained, dst.data() + pos);
        }
    });
    return out;
}

V rotate(const V& x, size_t shift) {
    if (!shift || !x.size())
        return x;
    if (columnar(x))
        return transform_columns(x, [&](const V& v, const auto&) { return rotate(v, shift); });
    const auto middle = shift * (x.size() / x.shape[0].length);
    auto out = allocate(element_form(x), x.shape);
    buffers(out, x, [&](auto& dst, const auto& src) {
        std::rotate_copy(src.data(), src.data() + middle, src.data() + src.size(), dst.data());
    });
    return out;
}

V permute(const V& x, const std::vector<size_t>& axes) {
    Shape shape;
    shape.reserve(axes.size());
    bool ordered = true;
    size_t last = 0;
    for (auto k : axes) {
        shape.push_back(x.shape[k]);
        if (x.shape[k].length > 1) {
            ordered &= last <= k;
            last = k;
        }
    }
    if (ordered || x.form || !x.size()) {
        auto result = x;
        result.shape = std::move(shape);
        return result;
    }
    if (columnar(x))
        return transform_columns(x, [&](const V& v, const auto&) { return permute(v, axes); });
    auto out = allocate(element_form(x), shape);
    // Collapse adjacent dimensions with contiguous source coordinates,
    // including across length-one axes. Compute strides only after the
    // empty check so even very large zero-volume shapes work.
    struct Run {
        size_t length, stride, index;
    };
    const auto steps = strides(x.shape);
    std::vector<Run> runs;
    for (auto axis : axes) {
        const auto n = x.shape[axis].length;
        if (n == 1)
            continue;
        if (!runs.empty() && runs.back().stride == n * steps[axis]) {
            runs.back().length *= n;
            runs.back().stride = steps[axis];
        } else
            runs.push_back({n, steps[axis], 0});
    }
    size_t width = 1, rows = 0;
    if (runs.back().stride == 1) {
        width = runs.back().length;
        runs.pop_back();
    } else if (runs.size() >= 2 && runs[runs.size() - 2].stride == 1 &&
               runs.back().stride == runs[runs.size() - 2].length) {
        // A batched matrix transpose remains a tiled transpose, even
        // when the batch dimensions themselves are permuted.
        rows = runs.back().length;
        width = rows * runs[runs.size() - 2].length;
        runs.resize(runs.size() - 2);
    }
    buffers(out, x, [&](auto& dst, const auto& src) {
        size_t source = 0;
        for (size_t i = 0; i < dst.size(); i += width) {
            if (rows)
                loops::transpose(dst.data() + i, src.data() + source, rows, width / rows);
            else if (width == 1)
                dst[i] = src[source];
            else
                std::copy_n(src.data() + source, width, dst.data() + i);
            for (size_t j = runs.size(); j-- > 0;) {
                auto& run = runs[j];
                if (++run.index < run.length) {
                    source += run.stride;
                    break;
                }
                source -= (run.length - 1) * run.stride;
                run.index = 0;
            }
        }
    });
    return out;
}

V transpose(const V& x) {
    const auto rank = x.shape.size();
    if (rank < 2)
        return x;
    if (rank > 2) {
        std::vector<size_t> reverse(rank);
        std::iota(reverse.rbegin(), reverse.rend(), 0);
        return permute(x, reverse);
    }
    auto shape = Shape{x.shape[1], x.shape[0]};
    if (x.form || shape[0].length <= 1 || shape[1].length <= 1) {
        auto result = x;
        result.shape = std::move(shape);
        return result;
    }
    if (columnar(x))
        return transform_columns(x, [](const V& v, const auto&) { return transpose(v); });
    auto out = allocate(element_form(x), shape);
    buffers(out, x, [&](auto& dst, const auto& src) {
        loops::transpose(dst.data(), src.data(), x.shape[0].length, x.shape[1].length);
    });
    return out;
}

Shape repeat_shape(const V& counts, const V& x) {
    if (x.scalar() || counts.kind != Kind::integer || counts.shape.size() != 1 ||
        x.shape[0] != counts.shape[0])
        throw std::invalid_argument("counts must match the leading axis");
    auto shape = x.shape;
    size_t n = 0;
    if (counts.form)
        n = unknown;
    else
        for (const auto& c : counts.get<Numbers>()) {
            auto amount = c.n.unsigned64();
            if (amount > INT64_MAX - n)
                throw std::overflow_error("replication length overflow");
            n += amount;
        }
    shape[0].length = n;
    return shape;
}

namespace {
P prepare(P counts, P source, Kind kind, Site site) {
    return result(site, [&] {
        auto plan = std::make_shared<Repeated>();
        if (source->kind == kind && source->shape.size() == 1 && !counts->form && !source->form) {
            // Validate at the original repeat, including counts on rows
            // that will not be observed by a later operation.
            auto shape = repeat_shape(*counts, *source);
            const auto n = shape[0].length;
            const auto maximum = kind == Kind::record ? Cells{}.max_size() : Strings{}.max_size();
            if (n >= 8 && n <= maximum && n / 2 >= source->size()) {
                plan->shape = std::move(shape);
                plan->source = *source;
                plan->counts = *counts;
                return stored(Kind::opaque, Resource(plan));
            }
        }
        plan->source = repeat(*counts, *source);
        return stored(Kind::opaque, Resource(plan));
    });
}
} // namespace
HAP_ENTRY P hp_repeat_records(P counts, P source, P, Site site) {
    return prepare(counts, source, Kind::record, site);
}
HAP_ENTRY P hp_repeat_inputs(P counts, P source, P, Site site) {
    return prepare(counts, source, Kind::text, site);
}

V repeat(const V& counts, const V& x) {
    auto shape = repeat_shape(counts, x);
    if (counts.form || x.form) {
        auto t = element_form(x);
        t.shape = shape;
        return t;
    }
    const auto& amounts = counts.get<Numbers>();
    const auto n = shape[0].length;
    if (n == amounts.size() &&
        std::ranges::all_of(amounts, [](const Exact& count) { return count.n.unsigned64() == 1; }))
        return x;
    if (columnar(x))
        return transform_columns(x, [&](const V& v, const auto&) { return repeat(counts, v); });
    if (shape.size() == 1 && exact(x.kind)) {
        // Construct wide values directly in their final storage.
        const auto& values = x.get<Numbers>();
        Numbers expanded;
        expanded.reserve(n);
        for (size_t i = 0; i < amounts.size(); ++i)
            expanded.insert(expanded.end(), amounts[i].n.unsigned64(), values[i]);
        return stored(x.kind, std::move(expanded), std::move(shape));
    }
    auto out = allocate(element_form(x), shape);
    if (!out.size())
        return out;
    const auto stride = strides(shape)[0];
    buffers(out, x, [&](auto& dst, const auto& src) {
        size_t pos = 0;
        for (size_t i = 0; i < amounts.size(); ++i) {
            const auto copies = static_cast<size_t>(amounts[i].n.unsigned64());
            if (!copies)
                continue;
            const auto total = copies * stride;
            if (stride == 1)
                std::fill_n(dst.data() + pos, total, src[i]);
            else {
                // Grow a run of identical rows from a single source
                // copy. Each extension uses disjoint complete ranges.
                auto first = dst.data() + pos;
                std::copy_n(src.data() + i * stride, stride, first);
                for (auto done = stride; done < total;) {
                    const auto more = std::min(done, total - done);
                    std::copy_n(first, more, first + done);
                    done += more;
                }
            }
            pos += total;
        }
    });
    return out;
}

// Concatenate the two final contiguous runs for each outer position.
// Used both by a leading join (one position) and by joined columns.
V concatenate(const V& x, const V& y, const Shape& shape, size_t outer) {
    // Compatibility and extent overflow were checked by the caller.
    // Always retain the left prototype for heterogeneous boxed arrays.
    if (shape == x.shape && !y.size())
        return x;
    if (x.kind != Kind::box && shape == y.shape && !x.size())
        return y;
    if (columnar(x) || columnar(y)) {
        const auto& layout = columnar(x) ? x : y;
        return transform_columns(layout, [&](const V&, const auto& name) {
            return concatenate(field(x, name), field(y, name), shape, outer);
        });
    }
    auto out = allocate(element_form(x), shape);
    if (!out.size())
        return out;
    buffers(out, x, [&](auto& dst, const auto& a) {
        const auto& b = y.get<std::decay_t<decltype(a)>>();
        const auto m = a.size() / outer, n = b.size() / outer;
        for (size_t i = 0; i < outer; ++i) {
            auto pos = dst.data() + i * (m + n);
            if (m)
                std::copy_n(a.data() + i * m, m, pos);
            if (n)
                std::copy_n(b.data() + i * n, n, pos + m);
        }
    });
    return out;
}
} // namespace hap::rt
