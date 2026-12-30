#include "core/words.hpp"
#include "common/recurrence.hpp"
#include "core/word_output.hpp"
#include "core/poll.hpp"
#include "core/slice.hpp"

#include <algorithm>
#include <cstring>

namespace hap::rt {
using WordKernel = uint64_t (HAPANTA_CALL *)(const void*, const void*, void*, size_t, size_t, size_t);
struct WordMap {
    WordKernel kernel{};
    RecurrenceShape shape;
    Kind output{};
    Strings labels;
};

HAP_ENTRY P hp_word_kernel(P fn, WordKernel kernel, const char* layout, Site site) {
    auto owner = std::make_shared<Callable>(*fn->get<Closure>());
    auto& r = owner->rules.at(0);
    auto words = std::make_shared<WordMap>();
    uint32_t descriptor;
    std::memcpy(&descriptor, layout, sizeof descriptor);
    const auto shape = RecurrenceShape::read(descriptor);
    if (!shape.mapping() || shape.scan || shape.countdown || r.effect || r.returns.form || !r.rcell ||
        !r.right.scalar() || spelling(r.right.kind) != scalar_name(shape.input) ||
        r.dyad != (shape.state != Scalar::none) || r.dyad != r.lcell ||
        (r.dyad && (!r.left.scalar() || spelling(r.left.kind) != scalar_name(shape.state))))
        fault(site, "inconsistent word map signature");
    words->kernel = kernel;
    words->shape = shape;
    words->output = kind_of(scalar_name(shape.output));
    auto data = layout + sizeof descriptor;
    const auto labels = uint8_t(*data++);
    for (unsigned i = 0; i < labels; ++i) {
        const auto size = uint8_t(*data++);
        words->labels.emplace_back(data, size);
        data += size;
    }
    r.words = std::move(words);
    return keep(stored(Kind::verb, std::move(owner)));
}

V map_words(const WordMap& m, P a, P b, size_t& failure) {
    if (b->form || (a && (a->form || (!a->scalar() && !b->scalar() && a->shape != b->shape))))
        return {};
    const auto& frame = a && b->scalar() ? a->shape : b->shape;
    const auto n = volume(frame);
    // Keep prototype evaluation (and any data-dependent guard) on the
    // normal path when there is no actual input element to evaluate.
    if (!n)
        return {};
    const auto out_kind = m.output == Kind::text ? Kind::u8 : m.output;
    auto output = word_output(out_kind, frame);
    auto dst = static_cast<uint8_t*>(writable_words(output));
    auto left = a ? static_cast<const uint8_t*>(input_data(*a)) : nullptr;
    auto right = static_cast<const uint8_t*>(input_data(*b));
    const auto stride_a = a && !a->scalar() ? word_width(m.shape.state) : 0;
    const auto stride_b = b->scalar() ? 0 : word_width(m.shape.input);
    const auto stride_out = word_width(m.shape.output);
    for (size_t i = 0; i < n;) {
        const auto amount = std::min<size_t>(n - i, poll_tasks ? 16384 : size_t{1} << 40);
        if (poll_tasks && i)
            poll_tasks();
        auto status = m.kernel(left ? left + i * stride_a : nullptr, right + i * stride_b,
                               dst + i * stride_out, amount, stride_a, stride_b);
        if (status) {
            if ((status >> 16) >= amount)
                throw std::logic_error("invalid word map position");
            failure = i + (status >> 16);
            return {};
        }
        i += amount;
    }
    if (m.output != Kind::text)
        return output;
    if (frame.empty())
        return text(m.labels.at(dst[0]));
    Strings strings;
    strings.reserve(n);
    for (size_t i = 0; i < n; ++i)
        strings.push_back(m.labels.at(dst[i]));
    return stored(Kind::text, std::move(strings), frame);
}
} // namespace hap::rt
