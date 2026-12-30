#include "standard/system/system.hpp"
#include "standard/system/time.hpp"
#include "core/immediate.hpp"
#include "core/debug.hpp"
#include "common/integer_slot.hpp"
#include <bit>
#include <cstring>
#include <typeinfo>

namespace hap::rt::lib {
namespace {
const host::Import& imported(P left, P right, SystemCall code, uint64_t slot) {
    const auto* api = host::get(slot);
    require(api && code && right && (left != nullptr) == api->dyad(), "invalid system call");
    return *api;
}

V dispatch(const host::Import& api, SystemCall code, const V& a, const V& b) {
    auto resource = handle<SystemPort>(api.dyad() ? a : b);
    if (api.dyad())
        return resource->dispatch(api, code, b);
    return resource->dispatch(api, code, unit());
}
bool direct_scope() {
    return !write_scope && !debug_attached && arena.depth + 1 < call_depth_limit;
}
const Clock* physical_port(P left, P right) {
    if (!left || !right || left->kind != Kind::opaque || !left->scalar() || left->form || right->form ||
        right->kind != Kind::unit || !right->scalar() || !left->payload)
        return nullptr;
    auto resource = left->payload->get_if<Resource>();
    const auto* value = resource ? resource->get() : nullptr;
    if (!value || typeid(*value) != typeid(Clock))
        return nullptr;
    auto port = static_cast<const Clock*>(value);
    return !port->logical && !port->life ? port : nullptr;
}
P unavailable(P wrapper, Site sites, IntegerSlot* out) {
    auto performed = sites + std::strlen(sites) + 1;
    auto use = performed + std::strlen(performed) + 1;
    auto tag = use + std::strlen(use) + 1;
    auto reply = map_reply(wrapper, outcome("unavailable"), use);
    out->handle = hp_read_tag(reply, nullptr, tag, use);
    return out->handle ? nullptr : reply;
}
} // namespace

// Signed query imports take a unit argument and require a physical
// timer. A prior unboxed success established those immutable facts.
// The dynamic restrictions are checked at every individual use.
HAP_ENTRY bool hp_permit_query(P left, P right) {
    if (!direct_scope())
        return false;
    auto port = physical_port(left, right);
    return port && port->timer;
}
HAP_ENTRY bool hp_repeat_query(const IntegerSlot* previous) {
    return !previous->handle && direct_scope();
}
HAP_ENTRY P hp_query_unavailable(P wrapper, Site sites, IntegerSlot* out) {
    return at(sites, [&] { return unavailable(wrapper, sites, out); });
}

HAP_ENTRY P hp_system(P left, P right, SystemCall code, Site location, uint64_t slot) {
    return result(location, [&] {
        Scope scope;
        const auto* api = &imported(left, right, code, slot);
        return deferred(left, right, "windows",
                        [api, code](const V& a, const V& b, Site) { return dispatch(*api, code, a, b); });
    });
}

// An adjacent single-use performance can borrow both live arguments.
// Keep transaction preflight on the same path as every deferred effect.
HAP_ENTRY P hp_system_now(P left, P right, SystemCall code, Site location, uint64_t slot, Site performed) {
    return result(location, [&] {
        Scope scope;
        if (write_scope) {
            auto task = hp_system(left, right, code, location, slot);
            return at(performed, [&] { return perform(*task, performed); });
        }
        const auto& api = imported(left, right, code, slot);
        require(!(left && left->form) && !right->form, "a form query cannot perform a request");
        const V empty;
        return at(performed, [&] { return dispatch(api, code, left ? *left : empty, *right); });
    });
}

// Only the raw integer arm has a proved consumer. Logical, rejected
// and unavailable replies continue through the original equation.
// In particular the import runs exactly once on every physical read.
HAP_ENTRY P hp_system_widen(P left, P right, SystemCall code, Site location, uint64_t slot, P mapper) {
    const Site performed = location + std::strlen(location) + 1;
    const Site use = performed + std::strlen(performed) + 1;
    const Site destination = use + std::strlen(use) + 1;
    return result(location, [&] {
        Scope scope;
        auto consume = [&](P reply) { return at(use, [&] { return invoke(*mapper, nullptr, reply, use); }); };
        if (write_scope || arena.depth >= call_depth_limit || left->form || right->form)
            return consume(hp_system_now(left, right, code, location, slot, performed));
        const auto& api = imported(left, right, code, slot);
        bool mapped = false;
        auto reply = at(performed, [&] {
            auto resource = handle<SystemPort>(*left);
            if (auto port = dynamic_cast<Clock*>(resource.get()))
                return port->read(api, code, *right, destination, mapped);
            return resource->dispatch(api, code, *right);
        });
        if (mapped)
            return reply;
        return consume(&reply);
    });
}

// Return an intact alternative on rejection. On success fill the
// caller's local slot with the signed payload or an ordinary handle.
// Both public entries perform the effect at this point, exactly once.
HAP_ENTRY P hp_system_slot(P left, P right, SystemCall code, Site sites, uint64_t slot, P wrapper,
                            IntegerSlot* out) {
    return at(sites, [&]() -> P {
        const auto& api = imported(left, right, code, slot);
        if (direct_scope() && api.access != host::Access::file) {
            const auto* port = physical_port(left, right);
            const bool wall = api.access == host::Access::wall;
            if (port && port->timer != wall) {
                uint64_t bits = 0;
                if (!Clock::physical(code, bits))
                    return unavailable(wrapper, sites, out);
                if (wall && bits > INT64_MAX)
                    out->handle = keep(natural(bits));
                else
                    *out = {nullptr, std::bit_cast<int64_t>(bits)};
                return nullptr;
            }
        }
        auto performed = sites + std::strlen(sites) + 1;
        auto use = performed + std::strlen(performed) + 1;
        auto tag = use + std::strlen(use) + 1;
        auto reply = hp_call_now(wrapper, left, right, sites, performed);
        out->handle = hp_read_tag(reply, nullptr, tag, use);
        return out->handle ? nullptr : reply;
    });
}
HAP_ENTRY P hp_system_project(P left, P right, SystemCall code, Site sites, uint64_t slot, P wrapper,
                               P* rejected) {
    IntegerSlot out;
    *rejected = hp_system_slot(left, right, code, sites, slot, wrapper, &out);
    if (*rejected)
        return nullptr;
    return out.handle ? out.handle : keep(integer(out.value));
}
} // namespace hap::rt::lib
