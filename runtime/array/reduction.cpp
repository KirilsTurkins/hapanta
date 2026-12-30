#include "array/array.hpp"
#include "core/byte_output.hpp"
#include "core/columns.hpp"
#include "core/fixed.hpp"
#include "core/word_output.hpp"
#include <cstring>
#include "array/joins.hpp"
#include "core/checked.hpp"
#include "core/accumulator.hpp"
#include "common/recurrence.hpp"
#include "core/slice.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <type_traits>
#include <optional>

namespace hap::rt {
namespace {
using R = Reduction;
using M = Math;

struct AxisPlan {
    Shape result;
    size_t length, stride, lanes, logical_stride;
    std::vector<size_t> source_steps;
    AxisPlan(const Shape& input, std::string_view axis, bool transposed = false) : result(input) {
        const auto i = axis_index(input, axis);
        length = input[i].length;
        logical_stride = strides(input)[i];
        stride = logical_stride;
        result.erase(result.begin() + static_cast<ptrdiff_t>(i));
        lanes = volume(result);
        if (transposed) {
            source_steps = strides(Shape(input.rbegin(), input.rend()));
            std::reverse(source_steps.begin(), source_steps.end());
            stride = source_steps[i];
            source_steps.erase(source_steps.begin() + static_cast<ptrdiff_t>(i));
        }
    }
    // A scan destination and a checked fault both use logical indices.
    // Only the source load follows the original untransposed layout.
    size_t logical(size_t lane) const {
        return (lane / logical_stride) * logical_stride * length + (lane % logical_stride);
    }
    size_t base(size_t lane) const {
        if (source_steps.empty())
            return logical(lane);
        if (source_steps.size() == 1)
            return lane * source_steps[0];
        return offset(lane, result, source_steps);
    }
};

// A primitive without observable faults can complete each pair as soon
// as its right child arrives. A bit in "used" denotes a complete subtree.
// Checked and user-defined verbs below keep the breadth-first fault order.
template <class T, class Fetch, class Combine> T pair_tree(size_t n, Fetch read, Combine combine) {
    std::array<T, std::numeric_limits<size_t>::digits> level;
    for (size_t used = 0; used < n; ++used) {
        T value = read(used);
        size_t depth = 0;
        for (auto bits = used; bits & 1; bits >>= 1, ++depth)
            value = combine(level[depth], value, used);
        level[depth] = std::move(value);
    }
    auto depth = std::countr_zero(n);
    auto result = std::move(level[depth]);
    for (auto bits = n & (n - 1); bits; bits &= bits - 1)
        result = combine(level[std::countr_zero(bits)], result, 0);
    return result;
}

// The first term seeds a strict fold. This preserves a singleton negative
// zero. Pair trees carry an odd term unchanged to the next level.
template <class T, class Fetch, class Combine, class Emit>
T ordered(const AxisPlan& p, size_t i, R mode, std::optional<T> seed, Fetch read, Combine combine,
          Emit write) {
    const auto base = p.base(i), destination = p.logical(i);
    if (mode == R::tree) {
        if constexpr (std::is_floating_point_v<T> || std::is_same_v<T, Exact>) {
            return pair_tree<T>(p.length, [&](size_t j) { return read(base + j * p.stride); }, combine);
        } else {
            std::vector<T> work;
            work.reserve(p.length);
            for (size_t j = 0; j < p.length; ++j)
                work.push_back(read(base + j * p.stride));
            size_t span = 1;
            for (size_t active = p.length; active > 1; active = (active + 1) / 2, span *= 2) {
                for (size_t j = 0; j < active / 2; ++j)
                    work[j] = combine(work[2 * j], work[2 * j + 1],
                                      destination + (2 * j + 1) * span * p.logical_stride);
                if (active % 2)
                    work[active / 2] = std::move(work[active - 1]);
            }
            return std::move(work.front());
        }
    }
    auto acc = seed ? std::move(*seed) : read(base);
    if (!seed && mode == R::scan)
        write(destination, acc);
    for (size_t j = seed ? 0 : 1; j < p.length; ++j) {
        const auto at = destination + j * p.logical_stride;
        acc = combine(acc, read(base + j * p.stride), at);
        if (mode == R::scan)
            write(at, acc);
    }
    return acc;
}
template <class T, class Combine>
void typed(const V& b, V& out, const AxisPlan& p, R mode, P seed, Combine combine) {
    const auto src = elements<T>(b);
    auto& dst = out.write<std::vector<T>>();
    std::optional<T> initial;
    if (seed)
        initial = seed->get<std::vector<T>>()[0];
    for (size_t i = 0; i < p.lanes; ++i) {
        auto z = ordered<T>(
            p, i, mode, initial, [&](size_t k) { return src[k]; }, combine,
            [&](size_t j, const T& x) { dst[j] = x; });
        if (mode != R::scan)
            dst[i] = std::move(z);
    }
}

template <class T> void numeric_axis(const V& b, V& out, const AxisPlan& p, R mode, M op, P seed, Site site) {
    typed<T>(b, out, p, mode, seed, [&](const T& a, const T& x, [[maybe_unused]] size_t index) -> T {
        if constexpr (std::is_integral_v<T>) {
            try {
                return checked_fixed(op, a, x);
            } catch (const std::overflow_error& e) {
                fault(site, e.what(), index);
            }
        } else {
            if (op == M::add)
                return a + x;
            if (op == M::sub)
                return a - x;
            if (op == M::mul)
                return a * x;
            if constexpr (std::is_floating_point_v<T>)
                return extreme(op, a, x);
            else
                return op == M::min ? std::min(a, x) : std::max(a, x);
        }
    });
}

void integer_totals(const V& b, V& out, const AxisPlan& p) {
    const auto data = elements<Exact>(b);
    auto& dst = out.write<Numbers>();
    for (size_t i = 0; i < p.lanes; ++i) {
        int64_t acc = 0;
        size_t index = p.base(i), j = 0;
        for (; j < p.length; ++j, index += p.stride) {
            int64_t x;
            if (!data[index].n.small_operand(x) || (x > 0 && acc > INT64_MAX - x) ||
                (x < 0 && acc < INT64_MIN - x))
                break;
            acc += x;
        }
        if (j == p.length)
            dst[i] = Exact(acc);
        else {
            ExactSum total(acc);
            for (; j < p.length; ++j, index += p.stride)
                total.add(data[index].n);
            dst[i] = Exact(total.finish());
        }
    }
}
V user_reduce(R mode, P seed, const V& data, const V& options, Site site) {
    auto fn = field(options, "verb");
    const auto axis = has(options, "axis") ? string(field(options, "axis")) : "";
    const AxisPlan p(data.shape, axis);
    if (!p.length && !seed && mode != R::scan)
        throw std::invalid_argument("user fold requires an identity");
    auto shape = mode == R::scan ? data.shape : p.result;
    if (data.form || !volume(shape)) {
        auto t = seed ? describe_value(*seed) : element_form(data);
        t.shape = append(shape, t.shape);
        return data.form ? t : allocate(element_form(t), t.shape);
    }
    Cells out(volume(shape));
    for (size_t i = 0; i < p.lanes; ++i) {
        auto z = ordered<V>(
            p, i, mode, seed ? std::optional{*seed} : std::nullopt, [&](size_t j) { return cell(data, j); },
            [&](const V& a, const V& b, size_t) { return invoke(fn, &a, &b, site); },
            [&](size_t j, const V& x) { out[j] = x; });
        if (mode != R::scan)
            out[i] = z;
    }
    return assemble(out, shape);
}
} // namespace

Kind reduction_kind(M op, P seed, const V& b) {
    const auto k = result_kind(op, seed ? seed->kind : b.kind, b.kind);
    if (seed && (!seed->scalar() || seed->kind != k))
        throw std::invalid_argument("expected a scalar seed of the element form");
    return k;
}
V reduce(R mode, M op, P seed, const V& b, std::string_view axis, Site site, bool transposed) {
    Shape reversed;
    if (transposed)
        reversed.assign(b.shape.rbegin(), b.shape.rend());
    const auto& input = transposed ? reversed : b.shape;
    AxisPlan p(input, axis, transposed);
    const auto& shape = mode == R::scan ? input : p.result;
    const auto k = reduction_kind(op, seed, b);
    if (b.form || (seed && seed->form))
        return form(k, shape);
    auto out = allocate(form(k), shape);
    if (!out.size())
        return out;
    if (!p.length) {
        auto z = seed ? *seed : identity(op, k);
        for (size_t i = 0; i < p.lanes; ++i)
            assign(out, i, z);
        return out;
    }
    if (k == Kind::integer && op == M::add && !seed && mode != R::scan) {
        integer_totals(b, out, p);
        return out;
    }
    if (k == Kind::flag) {
        typed<uint8_t>(b, out, p, mode, seed, [&](uint8_t a, uint8_t x, size_t) -> uint8_t {
            return op == M::land ? a && x : op == M::lor ? a || x : a != x;
        });
        return out;
    }
    if (floating(k) || fixed(k) || exact(k)) {
        if (k == Kind::f32)
            numeric_axis<float>(b, out, p, mode, op, seed, site);
        else if (k == Kind::f64)
            numeric_axis<double>(b, out, p, mode, op, seed, site);
        else if (fixed(k))
            with_fixed(k, [&]<class T> { numeric_axis<T>(b, out, p, mode, op, seed, site); });
        else
            numeric_axis<Exact>(b, out, p, mode, op, seed, site);
        return out;
    }
    for (size_t i = 0; i < p.lanes; ++i) {
        auto z = ordered<V>(
            p, i, mode, seed ? std::optional{*seed} : std::nullopt, [&](size_t j) { return cell(b, j); },
            [&](const V& a, const V& x, size_t) { return math(op, &a, x, site); },
            [&](size_t j, const V& x) { assign(out, j, x); });
        if (mode != R::scan)
            assign(out, i, z);
    }
    return out;
}

#define REDUCE_NATIVE(name, op, kind)                                                                        \
    HAP_ENTRY P hp_##kind##_##name(P seed, P x, const char* axis, Site site) {                              \
        return result(site, [&] { return reduce(R::kind, M::op, seed, *x, axis, site); });                   \
    }                                                                                                        \
    HAP_ENTRY P hp_transposed_##kind##_##name(P seed, P x, const char* axis, Site site) {                   \
        return result(site, [&] { return reduce(R::kind, M::op, seed, *x, axis, site, true); });             \
    }
#define REDUCTIONS(name, op)                                                                                 \
    REDUCE_NATIVE(name, op, fold)                                                                            \
    REDUCE_NATIVE(name, op, tree)                                                                            \
    REDUCE_NATIVE(name, op, scan)
REDUCTIONS(add, add)
REDUCTIONS(mul, mul)
REDUCTIONS(sub, sub)
REDUCTIONS(min, min)
REDUCTIONS(max, max)
REDUCTIONS(and, land)
REDUCTIONS(or, lor)
REDUCTIONS(xor, lxor)
#undef REDUCTIONS
#undef REDUCE_NATIVE

namespace {
using Transition = uint64_t (HAPANTA_CALL *)(const void*, const void*, void*, size_t);

void* output_data(V& x) {
    return std::visit(
        [](auto& items) -> void* {
            if constexpr (requires { items.data(); })
                return items.data();
            else
                throw std::logic_error("invalid recurrence result");
        },
        x.payload->edit());
}
} // namespace

// A record kernel updates a small set of word-sized slots atomically
// with respect to the next iteration. Scans write one dense column per
// field. A failed operation leaves the old slots available for replay.
using RecordStep = uint64_t (HAPANTA_CALL *)(uint64_t*, const void*, void* const*, size_t);
HAP_ENTRY P hp_record_reduce(P seed, P data, P fn, Site site, RecordStep step, Site layout) {
    return result(site, [&] {
        unsigned bits;
        std::memcpy(&bits, layout, sizeof(bits));
        const auto shape = RecurrenceShape::read(bits);
        const auto count = static_cast<unsigned char>(layout[4]);
        auto original = [&] {
            return user_reduce(shape.scan ? R::scan : R::fold, seed, materialize(*data), tag("verb", *fn),
                               site);
        };
        if (seed->form || seed->kind != Kind::record || !seed->scalar() ||
            seed->get<Fields>().size() != count || data->form || data->shape.size() != 1 ||
            spelling(data->kind) != scalar_name(shape.input) || !data->size() ||
            arena.depth >= call_depth_limit)
            return original();
        const auto& fields = seed->get<Fields>();
        std::array<uint64_t, 2 * max_state_fields> state{};
        auto p = layout + 5;
        unsigned i = 0;
        for (const auto& [name, x] : fields) {
            const auto type = Scalar(static_cast<unsigned char>(*p++));
            const auto size = static_cast<unsigned char>(*p++);
            if (name != std::string_view(p, size) || !x.scalar() || x.form ||
                spelling(x.kind) != scalar_name(type))
                return original();
            p += size;
            if (type == Scalar::flag)
                state[i++] = x.get<Flags>()[0];
            else
                state[i++] = with_fixed(
                    x.kind, [&]<class T> { return static_cast<uint64_t>(x.get<std::vector<T>>()[0]); });
        }
        Fields columns;
        std::array<void*, max_state_fields> dest{};
        if (shape.scan) {
            i = 0;
            for (const auto& [name, x] : fields) {
                auto value = word_output(x.kind, data->shape);
                dest[i++] = writable_words(value);
                columns.emplace(name, std::move(value));
            }
        }
        const auto failure = step(state.data(), input_data(*data), dest.data(), data->size());
        if (!failure && shape.scan)
            return column_records(std::move(columns));
        Fields values;
        i = 0;
        for (const auto& [name, x] : fields) {
            const auto word = state[i++];
            values.emplace(name, x.kind == Kind::flag ? flag(word != 0) : fixed_literal(x.kind, word));
        }
        auto previous = record(std::move(values));
        if (!failure)
            return previous;
        if (failure > data->size())
            throw std::logic_error("invalid record fold fault position");
        auto item = slice_item(*data, failure - 1);
        invoke(*fn, &previous, &item, site);
        return original();
    });
}

// A proven step has a fixed state type. A borrowed input is never
// writable here. Only the new accumulator or scan vector can be updated.
HAP_ENTRY P hp_step_reduce(P seed, P data, P fn, Site site, Transition step, unsigned layout) {
    return result(site, [&] {
        const auto shape = RecurrenceShape::read(layout);
        auto original = [&] {
            return user_reduce(shape.scan ? R::scan : R::fold, seed, materialize(*data), tag("verb", *fn),
                               site);
        };
        if (!seed->scalar() || seed->form || data->form || data->shape.size() != 1 ||
            scalar_name(shape.state) != spelling(seed->kind) ||
            scalar_name(shape.input) != spelling(data->kind) || data->size() >= (uint64_t{1} << 48))
            return original();
        auto out = shape.scan && (seed->kind == Kind::u8 || seed->kind == Kind::flag)
                       ? byte_output(seed->kind, data->shape)
                       : allocate(form(seed->kind), shape.scan ? data->shape : Shape{});
        auto status = step(input_data(*seed), input_data(*data), output_data(out), data->size());
        if (!status)
            return out;
        // A failed step saves the previous state. Re-run just that step
        // through its original body for the exact arithmetic diagnostic.
        auto index = status >> 16;
        if (index >= data->size())
            throw std::logic_error("invalid recurrence fault index");
        auto previous = shape.scan ? cell(out, index) : out;
        auto item = slice_item(*data, index);
        invoke(*fn, &previous, &item, site);
        return original();
    });
}

namespace {
P join_reduce(R mode, P a, P b, P params, Site site, const char* plan) {
    return result(site, [&] {
        auto value = join_sequence(a, *b, *params, plan);
        if (value.payload)
            return value;
        return user_reduce(mode, a, *b, *params, site);
    });
}
} // namespace
HAP_ENTRY P hp_join_fold(P a, P b, P params, Site site, const char* plan) {
    return join_reduce(R::fold, a, b, params, site, plan);
}
HAP_ENTRY P hp_join_tree(P a, P b, P params, Site site, const char* plan) {
    return join_reduce(R::tree, a, b, params, site, plan);
}
HAP_ENTRY P hp_fold(P a, P b, P params, Site s) {
    return result(s, [&] { return user_reduce(R::fold, a, *b, *params, s); });
}
HAP_ENTRY P hp_tree(P a, P b, P params, Site s) {
    return result(s, [&] { return user_reduce(R::tree, a, *b, *params, s); });
}
HAP_ENTRY P hp_scan(P a, P b, P params, Site s) {
    return result(s, [&] { return user_reduce(R::scan, a, *b, *params, s); });
}
} // namespace hap::rt
