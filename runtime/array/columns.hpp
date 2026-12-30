#pragma once
#include "common/integer_slot.hpp"
#include "common/loop.hpp"
#include "core/slice.hpp"

namespace hap::rt::columns {
using Type = loop::Element;
using Code = bool (HAPANTA_CALL *)(const loop::Frame*, int64_t*);

// Skip unrelated fields without comparing a whole string when even the
// first code unit differs. The comparison order is the map's byte order.
inline int compare(const std::string& field, const std::string_view key) {
    if (field.empty())
        return -1;
    auto first = int(uint8_t(field.front())) - int(uint8_t(key.front()));
    if (first || (field.size() == 1 && key.size() == 1))
        return first;
    return field.compare(key);
}

// A verified entry consists solely of exact scalar parameters and
// fixed-width vectors. No rank product or temporary owner is required.
// Borrowed slices use the bounds of their actual owner.
inline bool input(loop::Frame& frame, unsigned slot, Type type, const V& x) {
    if (x.form || !x.payload)
        return false;
    auto& port = frame.ports[slot];
    frame.upper[slot] = UINT32_MAX;
    if (type == Type::integer) {
        if (x.kind != Kind::integer || !x.scalar())
            return false;
        port.data = nullptr;
        // A projected scalar is normally stored directly. Borrowed
        // scalar views use the original slice-aware projection.
        auto* values = x.payload->get_if<Numbers>();
        const auto& number = values ? values->front() : elements<Exact>(x).front();
        return number.n.fits_signed(port.value);
    }
    if (x.shape.size() != 1 || !x.shape.front().name.empty())
        return false;
    const auto length = x.shape.front().length;
    if (length > INT32_MAX)
        return false;
    port.value = int64_t(length);
    if (type == Type::i32) {
        if (x.kind != Kind::i32)
            return false;
        const auto* part = borrowed(x);
        const auto& base = part ? *part->owner : *x.payload;
        const auto* data = base.get_if<Ints>();
        if (!data)
            return false;
        port.data = part ? data->data() + part->first : data->data();
        frame.upper[slot] = base.i32_upper();
        auto* sequence = base.progression();
        frame.set_ascending(slot, sequence && sequence->step == 1);
        return true;
    }
    if (type == Type::u8 || type == Type::flag) {
        if (x.kind != (type == Type::flag ? Kind::flag : Kind::u8))
            return false;
        port.data = elements<uint8_t>(x).data();
    } else if (type == Type::i64 && x.kind == Kind::i64)
        port.data = elements<int64_t>(x).data();
    else if (type == Type::f64 && x.kind == Kind::f64)
        port.data = elements<double>(x).data();
    else
        return false;
    return true;
}

// Keep only the calling convention of the most recent column argument.
// No code result, scratch buffer or count derived by the loop can survive
// a call. A weak owner also distinguishes allocations at the same address.
struct Projection;
inline thread_local const Projection* current = nullptr;
struct Projection {
    ~Projection() {
        if (current == this)
            current = nullptr;
    }
    loop::Frame frame;
    // The projection and the evaluation arena are local to the same
    // thread. Capture the address once, never the current nesting level.
    const size_t* depth = &arena.depth;
    Code kernel = nullptr;
    P result_tag = nullptr;
    Site method = nullptr;
    const Storage* identity = nullptr;
    uint32_t revision = UINT32_MAX;
    std::weak_ptr<Storage> owner;

    bool accepts(const Storage* storage) const noexcept {
        return method && identity == storage && revision != UINT32_MAX &&
               storage->record_revision() == revision && !owner.expired();
    }
    bool evaluate(IntegerSlot& answer) const {
        // A verified, scratch-free leaf has no calls that can re-enter us.
        // A declined result is discarded by the caller. Set the tag
        // before entering so control can pass straight to the leaf.
        answer.handle = result_tag;
        return kernel(&frame, &answer.value);
    }
};

// The same descriptor is valid for the general call path. Collect the
// input ports of a small immutable row in field-name order.
inline bool project(loop::Frame& frame, Site descriptor, const Fields& fields) {
    const auto count = uint8_t(descriptor[0]);
    descriptor += 3;
    auto cursor = fields.begin();
    for (unsigned i = 0; i < count; ++i) {
        const auto slot = uint8_t(descriptor[0]);
        const auto size = uint8_t(descriptor[2]);
        const auto type = Type(descriptor[3] & 63);
        const std::string_view key(descriptor + 4, size);
        descriptor += 4 + size;
        for (;;) {
            if (cursor == fields.end())
                return false;
            const auto order = compare(cursor->first, key);
            if (order > 0)
                return false;
            if (!order)
                break;
            ++cursor;
        }
        if (!input(frame, slot, type, cursor->second))
            return false;
        if (i + 1 < count)
            ++cursor;
    }
    return true;
}

inline bool invoke(Code run, Site descriptor, const std::shared_ptr<Storage>& storage, const Fields& fields,
                   IntegerSlot& answer) {
    static thread_local Projection last;
    if (descriptor != last.method || !last.accepts(storage.get())) {
        // A failed projection can have overwritten earlier ports.
        last.method = nullptr;
        if (!project(last.frame, descriptor, fields))
            return false;
        last.owner = storage;
        last.identity = storage.get();
        last.revision = storage->record_revision();
        last.result_tag = Type(descriptor[1]) == Type::i32 ? &IntegerSlot::word32 : nullptr;
        last.method = descriptor;
    }
    last.kernel = run;
    current = &last;
    return last.evaluate(answer);
}
} // namespace hap::rt::columns
