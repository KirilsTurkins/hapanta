#include "values/publication.hpp"
#include "values/entry.hpp"
#include "common/byte_pair.hpp"
#include "array/lookup.hpp"
#include "core/algorithm.hpp"

namespace hap::rt {
HAP_ENTRY P hp_rule_p(Native body, P env, P b, Site s);
HAP_ENTRY P hp_index_rule(P fn, P keys, uint64_t member, Site site);
HAP_ENTRY P hp_box_field(P fn, P rows, const char* name, Site site);
} // namespace hap::rt

namespace hap::rt::transient {

HAP_ENTRY Word hp_local_owned_rule(Native body, Word env, Word right, Space*, Site declaration) {
    auto node = object(env, Layout::slots);
    if (right != wildcard || !node)
        return 0;
    const auto& slots = *static_cast<const Slots*>(node->data);
    if (slots.size != node->size)
        return 0;
    unsigned visits = 128;
    Cells captured;
    captured.reserve(slots.size);
    for (size_t i = 0; i < slots.size; ++i) {
        auto value = publish(slots.items[i], 0, visits);
        if (!value)
            return 0;
        captured.push_back(std::move(*value));
    }
    auto values = stored(Kind::any, std::move(captured));
    const V pattern{};
    return borrow(hp_rule_p(body, &values, &pattern, declaration));
}

HAP_ENTRY Word hp_local_index_rule(Word verb, Word keys, uint64_t member, Space*, Site site) {
    auto fn = handle(verb);
    Arguments args;
    if (!fn || fn->kind != Kind::verb || !fn->scalar() || fn->form || !args.prepare(0, keys))
        return 0;
    return borrow(hp_index_rule(fn, args.b, member, site));
}

HAP_ENTRY Word hp_local_box_field(Word verb, Word rows, Site name, Space*, Site site) {
    auto fn = handle(verb);
    auto data = handle(rows);
    if (!fn || !data || data->kind != Kind::record || data->form || data->scalar() || !data->size() ||
        !has(element_form(*data), name))
        return 0;
    return borrow(hp_box_field(fn, data, name, site));
}

// As in the ordinary projection, a non-applicable index leaves the
// original lookup and its exact failure site in control.
HAP_ENTRY Word hp_local_index_value(Word verb, Word key, Word source, Space* space, Site plan) {
    auto fn = handle(verb);
    auto table = handle(source);
    if (!fn || !table || !space->calls_left || space->depth >= call_depth_limit)
        return no;
    if (*plan == 'b')
        if (auto fields = object(key, Layout::fields))
            if (auto answer = indexed_record(fn, *fields, table, plan + 1, *space)) {
                --space->calls_left;
                return answer;
            }
    Arguments args;
    if (!args.prepare(0, key))
        return no;
    auto answer = hp_index_value(fn, args.b, table, plan);
    if (!answer)
        return no;
    --space->calls_left;
    return borrow(answer);
}

// A caller that needs the position itself uses the same validated
// index as a projected lookup. A declined probe leaves full dispatch
// responsible for shape checks, equality and diagnostics.
Word indexed_position(P fn, Word query, Space& space) {
    const auto box = object(query, Layout::box);
    if (box) {
        query = *static_cast<const Word*>(box->data);
        if (auto fields = object(query, Layout::fields))
            if (auto result = indexed_record(fn, *fields, nullptr, nullptr, space))
                return result;
    }
    Arguments args;
    if (!args.prepare(0, query))
        return 0;
    auto pos = rt::indexed_position(fn, args.b, box != nullptr);
    if (!pos)
        return 0;
    if (*pos == unknown)
        return tag_value(space, "absent", nothing);
    auto n = *pos <= INT64_MAX ? number_word(static_cast<int64_t>(*pos)) : 0;
    return n ? tag_value(space, "found", n) : 0;
}

using Primitive = P (*)(P a, P b, P context, Site site);
// The planner selects only non-consuming operations that return their
// own handle. Nothing can retain a pointer into this stack frame.
HAP_ENTRY Word hp_local_owned(Word a, Word b, Word c, Space*, Primitive body, Site site) {
    Arguments args;
    if (!args.prepare(a, b))
        return 0;
    auto third = handle(c);
    std::optional<V> owned;
    if (c && !third) {
        unsigned visits = 128;
        owned = publish(c, 0, visits);
        if (!owned)
            return 0;
        third = &*owned;
    }
    return borrow(body(args.a, args.b, third, site));
}

// A pure standard-library operation uses its existing native ABI,
// validation and source location. No operation, resource or callback
// can pass through this shortcut.
HAP_ENTRY Word hp_local_byte_pair(Word a, Word b, const standard::BytePair* body, Space* space, Site site) {
    std::string_view left, right;
    if (!byte_span(a, left) || !byte_span(b, right))
        return 0;
    if (body->test)
        return truth_word(at(site, [&] { return body->test(left, right); }));
    // Reserve the entire reply before invoking the provider. On failure
    // the ordinary entry still owns validation and its original site.
    auto data = space->take<uint8_t>(body->width);
    if (!data)
        return 0;
    auto reply = space->put(Layout::bytes, data, body->width);
    if (!reply)
        return 0;
    at(site, [&] { body->write(left, right, data); });
    return reply;
}

HAP_ENTRY Word hp_local_native(Word a, Word b, Primitive body, Space*, Site site) {
    Arguments args;
    if (!args.prepare(a, b) || args.b->kind > Kind::unit || (a && args.a->kind > Kind::unit))
        return 0;
    return borrow(body(args.a, args.b, nullptr, site));
}

} // namespace hap::rt::transient
