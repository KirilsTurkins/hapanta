#pragma once

#include "core/value.hpp"

#include <span>

namespace hap::rt {
// Only certified read-only operations accept a slice. Keeping the original
// payload alive also prevents a later last-use call from writing into it.
inline const BufferSlice* borrowed(const V& x) {
    return x.payload ? x.payload->slice() : nullptr;
}
// Nonempty subranges keep the original stride. A reader can inspect
// the descriptor without constructing the full-width backing vector.
inline std::optional<Progression> progression(const V& x) {
    if (x.kind != Kind::i32 || x.form || !x.payload || x.shape.size() != 1 || !x.shape[0].length)
        return {};
    const auto* part = borrowed(x);
    auto* line = (part ? part->owner : x.payload)->progression();
    if (!line)
        return {};
    const auto offset = part ? part->first : 0;
    assert(offset < line->count && x.shape[0].length <= line->count - offset);
    return Progression{line->at(uint32_t(offset)), line->step, uint32_t(x.shape[0].length)};
}
inline const BufferSlice* whole_text(const V& x) {
    const auto* part = borrowed(x);
    if (!part || part->first || x.kind != Kind::u8)
        return nullptr;
    auto owner = part->owner->get_if<Strings>();
    return owner && owner->front().size() == x.size() ? part : nullptr;
}
inline bool slice_type(Kind k) {
    return fixed(k) || floating(k) || exact(k) || k == Kind::flag;
}
template <class T> std::span<const T> elements(const V& x) {
    if (auto part = borrowed(x)) {
        if constexpr (std::is_same_v<T, uint8_t>) {
            if (const auto* strings = part->owner->get_if<Strings>()) {
                const auto& bytes = strings->front();
                return {reinterpret_cast<const uint8_t*>(bytes.data()) + part->first, x.size()};
            }
        }
        const auto* base = part->owner->get_if<std::vector<T>>();
        if (!base)
            throw std::bad_variant_access();
        return std::span<const T>(*base).subspan(part->first, x.size());
    }
    return x.get<std::vector<T>>();
}
template <class T> std::span<const T> elements(V&&) = delete;
V borrow_utf8(const V& x);
V borrow_slice(const V& x, size_t lo, size_t hi);
V materialize(const V& x);
V slice_item(const V& x, size_t index);
const void* input_data(const V& x);
} // namespace hap::rt
