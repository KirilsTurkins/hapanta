#pragma once

#include "x64/value_plan.hpp"
#include "common/value_node.hpp"

namespace hap::x64::value_code {
// Facts about the result *inside* a compact invocation. These are
// stronger than the public value form. An arbitrary text can be owned,
// while a successful decode always returned a transient text node.
// Every producer below declines on failure. No alternative representation
// can reach a consumer on a successful continuation of this invocation.
class ViewFacts {
    using View = Guarded::View;
    using K = ir::Arg::Kind;
    using Mode = Step::Mode;
    std::vector<View> views;

    View get(const ir::Arg& arg) const {
        return arg.kind == K::value ? views.at(arg.id()) : View::unknown;
    }
    View transfer(Step& step) const {
        if (step.entry != Step::Entry::dispatch || step.continuation)
            return View::unknown;
        if (step.mode == Mode::alias)
            return get(step.args[0]);
        const auto& op = step.helper;
        if (step.mode == Mode::gather && op == "hp_local_encoded_spans")
            return View::bytes;
        if (step.mode != Mode::invoke)
            return View::unknown;
        auto& check = step.guarded;
        switch (check.kind) {
        case Guarded::digit_query:
        case Guarded::digits: {
            const auto source = get(step.args[check.kind == Guarded::digit_query ? 1 : 0]);
            if (source == View::bytes || source == View::byte_span)
                check.view = source;
            return View::unknown;
        }
        case Guarded::mapped_stream:
            if (get(step.args[1]) == View::bytes)
                check.view = View::bytes;
            return check.view == View::bytes ? View::bytes : View::byte_span;
        case Guarded::element: {
            // This guard only exists for scalar ordinals. If the
            // ordinal is out of bounds, the helper must still run.
            const auto source = get(step.args[0]);
            if (source == View::words || source == View::pieces) {
                check.view = source;
                return View::text;
            }
            if (source == View::bytes)
                check.view = source;
            return View::unknown;
        }
        case Guarded::size:
        case Guarded::rank:
        case Guarded::empty: {
            const auto source = get(step.args[1]);
            if (source == View::words || source == View::pieces || source == View::bytes)
                check.view = source;
            return View::unknown;
        }
        case Guarded::utf8_length:
            if (get(step.args[1]) == View::text)
                check.view = View::text;
            return View::unknown;
        case Guarded::choices:
        case Guarded::spelling:
        case Guarded::byte_slice: {
            using rt::transient::Layout;
            const auto source = get(step.args[0]);
            if ((source == View::text && check.tag == static_cast<uint8_t>(Layout::text)) ||
                (source == View::bytes && check.tag == static_cast<uint8_t>(Layout::bytes)))
                check.view = source;
            return View::unknown;
        }
        default:
            break;
        }
        // String lists are arrays of TextItem, including the empty
        // list of names. A full split always contains its last field.
        if (op == "hp_local_split_text" || op == "hp_local_split_ascii")
            return View::pieces;
        if (op == "hp_local_field_names")
            return View::words;
        // These helpers validate the whole vector and return the input
        // word. A known descriptor survives, as does a borrowed handle.
        if (op == "hp_local_byte_stream" || op == "hp_local_mapped_stream") {
            const auto source = get(step.args[op == "hp_local_byte_stream" ? 0 : 1]);
            return source == View::bytes ? View::bytes : View::byte_span;
        }
        if (op == "hp_local_pack_bytes" || op == "hp_local_byte_select")
            return View::bytes;
        // A no-op replacement or round-trip can return its original
        // argument, which can be owned. Do not infer a view from it.
        if (op == "hp_local_split_item" || op == "hp_local_decode")
            return View::text;
        return View::unknown;
    }

  public:
    explicit ViewFacts(size_t count) : views(count) {}
    void define(ir::Id id, Step& step) {
        views.at(id) = transfer(step);
    }
};
} // namespace hap::x64::value_code
