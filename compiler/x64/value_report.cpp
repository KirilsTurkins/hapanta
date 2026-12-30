#include "x64/value_report.hpp"
#include "x64/byte_class.hpp"
#include "common/byte_query.hpp"
#include "common/byte_window.hpp"
#include "common/member_query.hpp"
#include "common/byte_text.hpp"
#include "common/byte_window.hpp"
#include "common/recovery_cost.hpp"
#include <algorithm>

namespace hap::x64::value_code {
void ValueReport::note(const char* label, size_t count) const {
    if (count)
        report.details.push_back(title + "  " + label + "=" + std::to_string(count));
}
void ValueReport::expanded(const Steps& steps, size_t total) {
    if (!total)
        return;
    size_t captured = 0, branches = 0, checked = 0, delegated = 0, forms = 0, local = 0;
    for (const auto& step : steps) {
        local += step.private_rule;
        captured +=
            step.helper == "hp_local_inline_env" || (step.private_rule && step.mode == Step::Mode::budget);
        checked += step.mode == Step::Mode::guarded_env && guarded_pattern(step.pattern);
        forms += !step.proved_form && step.mode == Step::Mode::guarded_env &&
                 (step.pattern == CallPattern::form_left || step.pattern == CallPattern::form_right);
        branches += step.mode == Step::Mode::join;
        delegated += step.in_wrapper;
    }
    // Guarded entries are also counted by pattern in emitted().
    expansions = total - checked;
    note("inlined guarded calls", checked);
    note("structural form guards", forms);
    note("elided closure calls", local);
    note("inlined captured calls", captured);
    note("inlined closed calls", expansions - captured);
    note("inlined branching calls", branches);
    note("calls inside expansions", delegated);
}
void ValueReport::grouped(const Steps& steps) const {
    size_t compacted = 0, streams = 0, dimensions = 0, counts = 0, memberships = 0, wide_records = 0;
    size_t encoded = 0, observations = 0, mapped = 0, valid = 0, windows = 0, boundaries = 0, roundtrips = 0;
    size_t ascii_splits = 0, split_counts = 0, split_items = 0, replacements = 0, selected_maps = 0,
           row_fields = 0;
    size_t widths = 0, splits = 0, searches = 0, edges = 0, kinds = 0, types = 0, overlays = 0, updates = 0,
           groups = 0, closures = 0, predicates = 0, parts = 0, range_matches = 0, shifts = 0, pairs = 0,
           choices = 0, stateful = 0;
    for (const auto& step : steps) {
        const auto& op = step.helper;
        streams += op == "hp_local_byte_stream";
        compacted += op == "hp_local_byte_select" || op == "hp_local_byte_select_text";
        counts += op == "hp_local_byte_query" && step.args[4].kind == ir::Arg::Kind::immediate &&
                  ByteQuery::read(step.args[4].bits).use == ByteUse::count;
        widths += op == "hp_local_utf8_length";
        splits += op == "hp_local_split_text" || op == "hp_local_split_ascii";
        ascii_splits += op == "hp_local_split_ascii";
        selected_maps += op == "hp_local_selected_each";
        row_fields += op == "hp_local_select_field";
        dimensions += op == "hp_local_shape_rank" || op == "hp_local_shape_item" ||
                      op == "hp_local_axis_count" || op == "hp_local_axis_item";
        split_counts += op == "hp_local_split_count" || op == "hp_local_split_empty";
        split_items += op == "hp_local_split_item";
        replacements += op == "hp_local_replace_text";
        searches += op == "hp_local_matching_positions" || op == "hp_local_reverse_lookup" ||
                    op == "hp_local_reverse_position";
        edges += op == "hp_local_byte_edge";
        kinds += op == "hp_local_is_kind";
        const auto membership = op == "hp_local_member_query";
        memberships += membership;
        choices +=
            op == "hp_local_choices" || (membership && MemberQuery::read(step.args[2].bits).vocabulary);
        types += op == "hp_local_is_type";
        overlays += op == "hp_local_overlay";
        updates += op == "hp_local_replace";
        encoded += op == "hp_local_encoded_spans";
        observations += op == "hp_local_join_query";
        groups += step.mode == Step::Mode::gather && op != "hp_local_join_query";
        wide_records += step.mode == Step::Mode::gather && op == "hp_local_fields";
        closures += op == "hp_local_closure";
        stateful += op == "hp_local_owned" && step.args[4].text == "hp_stateful";
        predicates += op == "hp_local_mapped_stream";
        roundtrips += op == "hp_local_roundtrip";
        if (op == "hp_local_window") {
            ++windows;
            const auto view = ByteWindow::read(step.args[4].bits);
            boundaries += view.from_text && view.to_text;
        }
        if (op == "hp_local_mapped_text") {
            ++mapped;
            valid += ByteText::read(step.args[4].bits).valid;
        }
        pairs += op == "hp_local_byte_pair";
        if (op == "hp_local_match_parts") {
            const auto view = PartMatch::read(step.args[5].bits);
            ++range_matches;
            ++parts;
            shifts += unsigned(view.left != 0) + unsigned(view.right != 0);
        }
        if (op == "hp_local_parts" || op == "hp_local_text_parts") {
            ++parts;
            shifts += unsigned(step.args[4].bits != 0) + unsigned(step.args[5].bits != 0);
        }
    }
    note("direct UTF-8 sizes", widths);
    note("direct text splits", splits);
    note("ASCII split scans", ascii_splits);
    note("maps over positions", selected_maps);
    note("indexed field reads", row_fields);
    note("direct shape queries", dimensions);
    note("direct split counts", split_counts);
    note("direct split selections", split_items);
    note("fused text replacements", replacements);
    note("fused searches", searches);
    note("byte edge searches", edges);
    note("direct byte selections", compacted);
    note("direct byte counts", counts);
    note("separate byte stream checks", streams);
    note("direct kind tests", kinds);
    note("packed text choices", choices);
    note("fused membership queries", memberships);
    note("scalar form tests", types);
    note("single field overlays", overlays);
    note("direct field updates", updates);
    note("grouped constructions", groups);
    note("grouped wide records", wide_records);
    note("UTF-8 byte joins", encoded);
    note("join observations", observations);
    note("packed closure environments", closures);
    note("private state constructors", stateful);
    note("fused byte predicates", predicates);
    note("guarded text round trips", roundtrips);
    note("fused byte windows", windows);
    note("UTF-8 boundary checks", boundaries);
    note("byte maps into text", mapped);
    note("proved UTF-8 outputs", valid);
    note("borrowed byte calls", pairs);
    note("direct range cuts", parts);
    note("direct text range comparisons", range_matches);
    note("folded index shifts", shifts);
}
void ValueReport::emitted(const Steps& steps, const Homes& homes) const {
    if (homes.direct) {
        const auto kept = unsigned(homes.keep_env) + unsigned(homes.keep_space);
        report.details.push_back(title + "  direct environment reads=" + std::to_string(homes.direct) +
                                 " kept registers=" + std::to_string(kept));
    }
    note("reused value reads", homes.reused);
    note("reused inline environments", homes.bindings);
    note("reused call bindings",
         std::ranges::count_if(steps, [](const Step& step) { return step.reuse_selection; }));
    note("forwarded across elided steps", homes.forwarded);
    note("value register assignments", homes.assignments);
    note("preserved value registers", homes.preserved.size());
    size_t bit_tests = 0, intervals = 0, proved_intervals = 0, inline_choices = 0;
    size_t extents = 0;
    size_t decisions = 0, truths = 0, logical = 0, flags = 0, byte_ranges = 0, byte_sets = 0;
    size_t mixed = 0;
    size_t unchanged = 0, scalar_results = 0, checked_results = 0, joined = 0;
    size_t jumps = 0, selected = 0, pairs = 0, linked = expansions, assertions = 0, inlined = 0, literals = 0,
           indexed = 0, projected = 0, repeats = 0, vectors = 0, streams = 0;
    size_t proved_views = 0, byte_spans = 0;
    size_t observations = 0, guards = 0, arithmetic = 0, primitive_pairs = 0, frames = 0, depths = 0,
           masks = 0, returns = 0, records = 0;
    for (const auto& step : steps) {
        jumps += step.entry != Step::Entry::dispatch;
        selected += guarded_pattern(step.pattern);
        pairs += paired_pattern(step.pattern);
        repeats += step.pure_tail();
        returns += step.output.storage != ReturnStorage::inspect;
        mixed += step.output.storage == ReturnStorage::mixed_records;
        unchanged += step.output.storage == ReturnStorage::unchanged;
        scalar_results += step.entry == Step::Entry::closed && step.output.tag != Tag::unknown;
        checked_results += step.entry == Step::Entry::captured && step.output.tag != Tag::unknown;
        joined += step.mode == Step::Mode::join && step.output.tag != Tag::unknown;
        linked += step.helper == "hp_local_closed" || step.helper == "hp_local_known";
        assertions += step.helper == "hp_local_assert";
        extents += step.test_only && step.guarded.kind == Guarded::empty;
        decisions += step.test_only && step.guarded.kind != Guarded::truth &&
                     step.guarded.kind != Guarded::logical && step.guarded.kind != Guarded::empty;
        intervals += step.guarded.kind == Guarded::interval;
        proved_intervals += step.guarded.kind == Guarded::interval && step.guarded.operand;
        logical += step.test_only && step.guarded.kind == Guarded::logical;
        flags += step.guarded.kind == Guarded::logical && step.guarded.operand;
        truths += step.guarded.kind == Guarded::truth;
        bit_tests += step.test_only && step.byte_filter && (step.condition == 0x84 || step.condition == 0x85);
        if (step.mode == Step::Mode::byte_test) {
            if (std::holds_alternative<ByteBitmap>(step.byte_filter->pattern))
                ++byte_sets;
            else
                ++byte_ranges;
        }
        inlined += step.mode == Step::Mode::scalar || step.mask_test();
        literals += step.guarded.kind == Guarded::spelling;
        inline_choices += step.guarded.kind == Guarded::choices;
        indexed += step.guarded.kind == Guarded::element || step.guarded.kind == Guarded::literal_element;
        vectors += step.guarded.kind == Guarded::literal_element;
        projected += step.guarded.kind == Guarded::projection;
        streams += step.guarded.kind == Guarded::mapped_stream;
        observations += step.guarded.observation();
        proved_views += step.guarded.known_view();
        byte_spans += step.guarded.view == Guarded::View::byte_span;
        primitive_pairs += step.guarded.pair_guard();
        arithmetic += step.guarded.kind == Guarded::arithmetic;
        guards += step.guarded.kind != Guarded::none && !step.guarded.observation();
        frames += step.frame_read();
        depths += step.depth_checked;
        records += step.mode == Step::Mode::record;
        masks += step.mask_test() || (step.mode == Step::Mode::scalar && step.helper == "hp_local_guard");
    }
    note("pure tail loops", repeats);
    if (!steps.empty() && steps.front().helper == "hp_local_countdown")
        note(steps.front().args[1].bits ? "bounded request countdowns" : "bounded word countdowns", 1);
    note("direct machine calls", jumps);
    note("guarded parameter calls", selected);
    note("guarded scalar dyads", pairs);
    note("direct storage returns", returns);
    note("mixed record returns", mixed);
    note("calls without scratch saves", unchanged);
    note("known scalar results", scalar_results);
    note("checked scalar results", checked_results);
    note("merged scalar results", joined);
    note("direct value calls", linked + selected);
    note("inline truth checks", assertions);
    note("inline scalar operations", inlined);
    note("direct comparison branches", decisions);
    note("direct extent branches", extents);
    note("integer interval tests", intervals);
    note("proven interval inputs", proved_intervals);
    note("direct truth branches", truths);
    note("guarded flag operations", flags);
    note("direct logical branches", logical);
    note("direct bit tests", bit_tests);
    note("byte range guards", byte_ranges);
    note("byte set guards", byte_sets);
    note("short literal comparisons", literals);
    note("inline text membership", inline_choices);
    note("guarded ordinal reads", indexed);
    note("indexed literal reads", vectors);
    note("guarded projected reads", projected);
    note("inline predicate entries", streams);
    note("guarded value reads", observations);
    note("proved node layouts", proved_views);
    note("validated byte spans", byte_spans);
    note("guarded scalar operations", guards);
    note("guarded arithmetic", arithmetic);
    note("guarded primitive pairs", primitive_pairs);
    note("inline frame operations", frames);
    note("reused depth checks", depths);
    note("inline record constructions", records);
    note("proved recovery costs", std::count_if(steps.begin(), steps.end(), [](const Step& s) {
             return rt::transient::RecoveryCost::read(s.recovery).visits > 1;
         }));
    note("inline radix decoders", std::ranges::count_if(steps, [](const Step& step) {
             return step.guarded.kind == Guarded::digits || step.guarded.kind == Guarded::checked_digits;
         }));
    note("inline mask guards", masks);
    report.details.push_back(title + "  native temporary values slots=" + std::to_string(homes.count) +
                             " elided=" + std::to_string(homes.elided));
}
} // namespace hap::x64::value_code
