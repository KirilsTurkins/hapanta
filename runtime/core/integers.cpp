#include "common/integer_slot.hpp"
#include "core/fixed.hpp"
#include "core/slice.hpp"

namespace hap::rt {
const V IntegerSlot::word32{Kind::i32, {}, true, {}};

V IntegerSlot::field() const {
    if (!handle)
        return integer(value);
    if (handle == &word32)
        return stored(Kind::i32, Ints{int32_t(value)});
    return *handle;
}

P IntegerSlot::publish() const {
    return handle && handle != &word32 ? handle : keep(field());
}

HAP_ENTRY P hp_widen(P, P, P, Site);

HAP_ENTRY void hp_slot_widen(IntegerSlot* out, P arg, P, Site site) {
    if (!arg->form && arg->scalar() && fixed(arg->kind)) {
        const bool fit = with_fixed(arg->kind, [&]<class T> {
            auto n = elements<T>(*arg).front();
            if (!std::in_range<int64_t>(n))
                return false;
            *out = {nullptr, int64_t(n)};
            return true;
        });
        if (fit)
            return;
    }
    out->handle = hp_widen(nullptr, arg, nullptr, site);
}

HAP_ENTRY void hp_slot_length(IntegerSlot* out, P arg, uint64_t trailing, Site) {
    const auto& shape = arg->shape;
    auto n = shape.empty() ? 1 : (trailing ? shape.back() : shape.front()).length;
    if (n <= INT64_MAX)
        *out = {nullptr, int64_t(n)};
    else
        out->handle = keep(n == unknown ? form(Kind::integer) : natural(n));
}

HAP_ENTRY P hp_materialize_integer(int64_t value) {
    return keep(integer(value));
}

// A failed machine operation can be evaluated at its own source site.
// Earlier operations, including system calls, never need to be replayed.
using Binary = P (*)(P, P, P, Site);
HAP_ENTRY P hp_slot_fallback(const IntegerSlot* a, const IntegerSlot* b, Binary apply, Site site) {
    auto x = a->publish();
    auto y = a == b ? x : b->publish();
    return apply(x, y, nullptr, site);
}
} // namespace hap::rt
