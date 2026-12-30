#include "core/algorithm.hpp"
#include "device/execute.hpp"
#include "device/host.hpp"
#include "device/placement.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#ifdef __aarch64__
#include <arm_neon.h>
#else
#include <emmintrin.h>
#endif

namespace hap::rt {
namespace {
bool finite(const Singles& values) {
    // Inspect exponent bits directly, including signaling NaNs. Do not
    // change the host FP environment or perform a library call per lane.
    size_t i = 0;
#ifdef __aarch64__
    const auto exponent = vdupq_n_u32(0x7f800000u);
    for (; i + 4 <= values.size(); i += 4) {
        const auto bits = vreinterpretq_u32_f32(vld1q_f32(values.data() + i));
        if (vmaxvq_u32(vandq_u32(bits, exponent)) == 0x7f800000u)
            return false;
    }
#else
    const auto exponent = _mm_set1_epi32(0x7f800000);
    for (; i + 4 <= values.size(); i += 4) {
        const auto bits = _mm_castps_si128(_mm_loadu_ps(values.data() + i));
        const auto bad = _mm_cmpeq_epi32(_mm_and_si128(bits, exponent), exponent);
        if (_mm_movemask_epi8(bad))
            return false;
    }
#endif
    for (; i < values.size(); ++i)
        if ((std::bit_cast<uint32_t>(values[i]) & 0x7f800000u) == 0x7f800000u)
            return false;
    return true;
}

using device::Image;
using device::Lane;
bool matches(Lane lane, Kind kind) {
    switch (lane) {
    case Lane::byte:
    case Lane::rgba:
        return kind == Kind::u8;
    case Lane::word:
        return kind == Kind::u32;
    case Lane::real:
        return kind == Kind::f32;
    case Lane::i32:
        return kind == Kind::i32;
    case Lane::integer:
        return kind == Kind::integer;
    }
    return false;
}

const Image* select(const Image& first, Kind kind) {
    const auto* image = &first;
    for (size_t i = 0; i < device::lane_count; ++i) {
        if (image->magic != device::format || image->target != first.target || image->arity != first.arity ||
            image->bytes > 65536)
            return nullptr;
        if (matches(image->lane, kind))
            return image;
        const auto stride = (sizeof(Image) + image->bytes + 7) & ~size_t{7};
        if (image->next != stride)
            break;
        image = reinterpret_cast<const Image*>(reinterpret_cast<const uint8_t*>(image) + stride);
    }
    return nullptr;
}

bool within(int64_t value, uint32_t limit) {
    return value >= -int64_t{limit} && value <= int64_t{limit};
}

// Only exact integers need repacking. A fixed integer vector is
// passed through without copying after its range check.
bool narrow(const Numbers& source, uint32_t limit, Ints& result) {
    result.reserve(source.size());
    for (const auto& x : source) {
        int64_t n;
        if (!x.d.one() || !x.n.small_operand(n) || !within(n, limit))
            return false;
        result.push_back(static_cast<int32_t>(n));
    }
    return true;
}
bool narrow(const Ints& source, uint32_t limit, Ints&) {
    return limit == (1u << 31) || std::ranges::all_of(source, [=](int32_t n) { return within(n, limit); });
}

template <class T> const auto& input(const T& source, const Ints& staged) {
    if constexpr (std::is_same_v<T, Numbers>)
        return staged;
    else
        return source;
}

using Values = std::span<const P>;

template <class T> V map(const Image& image, Values arguments, const V& frame, device::Dispatch* submit) {
    const auto count = frame.size() / (image.lane == Lane::rgba ? 4 : 1);
    std::array<device::Input, device::max_inputs> sources{};
    std::array<Ints, device::max_inputs> packed;
    for (size_t i = 0; i < arguments.size(); ++i) {
        const auto* arg = arguments[i];
        const auto* source = arg->payload->get_if<T>();
        if (!source || source->size() != arg->size())
            return {};
        if constexpr (std::is_same_v<T, Numbers> || std::is_same_v<T, Ints>) {
            if (!narrow(*source, image.limit, packed[i])) {
                if (image.trace())
                    std::fprintf(stderr,
                                 "Hapanta GPU CPU fallback lanes=%zu arity=%u input magnitude exceeds %u\n",
                                 count, image.arity, image.limit);
                return {};
            }
        }
        if constexpr (std::is_same_v<T, Singles>) {
            if (!finite(*source))
                return {};
        }
        sources[i] = {input(*source, packed[i]).data(), source->size() != frame.size()};
    }
    std::conditional_t<std::is_same_v<T, Numbers>, Ints, T> output(frame.size());
    const device::Inputs inputs{sources.data(), arguments.size()};
    const auto status = submit ? device::execute(image, inputs, output.data(), count, *submit)
                               : device::host_map(image, inputs, output.data(), count);
    // Keep host fault, NaN and overflow semantics. Never publish partial
    // output, even when a later chunk or the return transfer failed.
    bool valid = status == device::Status::complete;
    if constexpr (std::is_same_v<T, Singles>)
        valid = valid && finite(output);
    // The automatic path reports successful submissions after stopping
    // its clock. Never train the model on the cost of writing a trace.
    if (image.trace() &&
        (!valid || image.mode == device::Mode::probe || image.target == device::Target::cpu)) {
        if (valid && submit)
            std::fprintf(
                stderr,
                "Hapanta GPU %s executed lanes=%zu arity=%u status=0 wait=%.0fns setup=%.0fns commands=%.0fns\n",
                device::description(image.target), count, image.arity, submit->wait, submit->setup,
                submit->commands);
        else
            std::fprintf(stderr, "Hapanta GPU %s lanes=%zu arity=%u status=%u\n",
                         valid ? "CPU SIMD" : "CPU fallback", count, image.arity,
                         static_cast<unsigned>(status));
    }
    if (!valid)
        return {};
    if constexpr (std::is_same_v<T, Numbers>) {
        Numbers exact;
        exact.reserve(count);
        for (auto value : output)
            exact.emplace_back(value);
        return stored(frame.kind, std::move(exact), frame.shape);
    } else
        return stored(frame.kind, std::move(output), frame.shape);
}

bool eligible(const V& input, bool rgba) {
    if (input.form || !input.payload || input.payload->slice() || !input.size())
        return false;
    return !rgba || (!input.scalar() && input.shape.back().length == 4 && !named(input.shape));
}
} // namespace

V device_map(const Rule& rule, P a, P b, device::Trial& trial) noexcept {
    const auto& first = *rule.device;
    try {
        if (!first.arity || first.arity > device::max_inputs || bool(a) != (first.arity == 2))
            return {};
        std::array<P, device::max_inputs> values{b, a};
        if (first.arity > 2) {
            if (!b->scalar() || b->kind != Kind::record || b->form)
                return {};
            const auto& fields = b->get<Fields>();
            for (size_t i = 0; i < first.arity; ++i) {
                const auto found = fields.find(device::input_keys[i]);
                if (found == fields.end())
                    return {};
                values[i] = &found->second;
            }
        }
        const Values arguments{values.data(), first.arity};
        const auto* selected = select(first, arguments.front()->kind);
        if (!selected)
            return {};
        const auto& image = *selected;
        const bool rgba = image.lane == Lane::rgba;
        const size_t cell_rank = rgba ? 1 : 0;
        // A single linear order requires equal frames or scalar
        // extension. Leave other agreement to ordinary evaluation.
        P frame = arguments.front();
        for (auto arg : arguments) {
            if (arg->kind != frame->kind || !eligible(*arg, rgba))
                return {};
            if (frame->shape.size() == cell_rank)
                frame = arg;
            else if (arg->shape.size() != cell_rank && arg->shape != frame->shape)
                return {};
        }
        using device::HostLoop;
        // The regular dense map already knows how to partition a large
        // float frame across CPU workers and preserve exceptional cells.
        // Keep it when it applies. The SIMD twin handles broadcasts,
        // packed pixels, expression regions and rules without that kernel.
        const bool specialized = image.lane == Lane::real && rule.kernel && rule.family == Family::map &&
                                 (!a || a->shape == b->shape);
        // A total byte transform is a native table, even when the general
        // scalar rule would be lifted once for each cell.
        const bool table = !a && rule.bytes.kernel && rule.bytes.accepts(*b);
        const auto path = specialized                                                   ? HostLoop::native
                          : image.cpu_offset                                            ? HostLoop::fused
                          : table                                                       ? HostLoop::table
                          : rule.kernel || rule.words                                   ? HostLoop::native
                          : rule.rcell && frame->shape.size() > rule.right.shape.size() ? HostLoop::cells
                                                                                        : HostLoop::primitive;
        unsigned vectors{};
        for (auto arg : arguments)
            vectors += arg->size() == frame->size();
        const auto count = frame->size() / (rgba ? 4 : 1);
        device::Reservation reservation;
        auto* submit = trial.choose(image, {count, vectors, path}, reservation) ? &trial.dispatch : nullptr;
        if (!submit && path != HostLoop::fused) {
            if (image.trace() && image.target == device::Target::cpu)
                std::fprintf(stderr, "Hapanta GPU CPU fallback lanes=%zu arity=%u status=1\n", count,
                             image.arity);
            return {};
        }
        switch (image.lane) {
        case Lane::byte:
        case Lane::rgba:
            return map<Bytes>(image, arguments, *frame, submit);
        case Lane::word:
            return map<std::vector<uint32_t>>(image, arguments, *frame, submit);
        case Lane::real:
            return map<Singles>(image, arguments, *frame, submit);
        case Lane::i32:
            return map<Ints>(image, arguments, *frame, submit);
        case Lane::integer:
            return map<Numbers>(image, arguments, *frame, submit);
        }
    } catch (...) {
        // Device staging is optional. Retry using the original CPU rule.
    }
    return {};
}

HAP_ENTRY P hp_device_rule(P fn, const device::Image* image, P, Site) {
    if (image->target == device::Target::cpu && !image->trace() && !image->cpu_offset && !image->next)
        return fn;
    const auto& original = *fn->get<Closure>();
    if (original.rules.size() != 1 || original.operation || original.request)
        return fn;
    auto f = std::make_shared<Callable>(original);
    auto& r = f->rules.front();
    if (r.dyad != (image->arity == 2) || r.effect || r.residual || r.rform || r.lform || r.literal)
        return fn;
    r.device = image;
    return keep(stored(Kind::verb, std::move(f)));
}
} // namespace hap::rt
