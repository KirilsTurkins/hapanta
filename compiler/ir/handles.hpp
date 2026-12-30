#pragma once

#include "ir/program.hpp"

namespace hap::ir {
inline bool binary_call(std::string_view t) {
    return t == "hp_utf8_points" || t == "hp_reinterpret" || t == "hp_pack_swap" || t == "hp_decode_swap" ||
           t == "hp_pack_little" || t == "hp_decode_little" || t == "hp_reverse_rows";
}
inline bool byte_selection(std::string_view t) {
    return t == "hp_byte_select" || t == "hp_byte_select_text";
}
inline bool byte_query_call(std::string_view t) {
    return byte_selection(t) || t == "hp_byte_query" || t == "hp_byte_positions";
}
inline bool expansion_call(std::string_view t) {
    return t == "hp_expand_fold" || t == "hp_expand_tree" || t == "hp_expand_fold_text" ||
           t == "hp_expand_tree_text" || t == "hp_expand_fold_decode" || t == "hp_expand_tree_decode";
}
inline bool sparse_expansion(std::string_view t) {
    return t == "hp_sparse_fold" || t == "hp_sparse_tree";
}
inline bool interval_lookup(std::string_view t) {
    return t == "hp_interval_up" || t == "hp_interval_down";
}
inline bool filtered_segment(std::string_view t) {
    return t == "hp_filtered_length" || t == "hp_filtered_widths" || t == "hp_filtered_text";
}
inline bool segment_call(std::string_view t) {
    return filtered_segment(t) || t == "hp_segment_length" || t == "hp_segment_widths" ||
           t == "hp_segment_text" || t == "hp_segment_scalars" || t == "hp_segment_read";
}
inline bool segment_fold_call(std::string_view t) {
    return t == "hp_segment_fold" || t == "hp_segment_record";
}
inline bool slice_producer(std::string_view t) {
    return t == "hp_borrow_take" || t == "hp_borrow_drop" || t == "hp_borrow_reshape" ||
           t == "hp_borrow_ravel" || t == "hp_borrow_utf8" || t == "hp_borrow_select";
}

// Only these argument slots accept a read-only contiguous subspan.
// The verifier uses the same list and checks the final ownership graph.
inline bool reads_slice(std::string_view t, size_t index) {
    if (t == "hp_borrow_utf8")
        return false;
    if (t == "hp_borrow_select")
        return index == 0;
    if (t == "hp_decode_digits")
        return index == 0;
    if (byte_selection(t))
        return index < 2 || index == 5;
    if (t == "hp_byte_query" || t == "hp_byte_positions" || t == "hp_lookup" || t == "hp_append_lookup" ||
        t == "hp_search" || segment_call(t) || segment_fold_call(t) || t == "hp_pattern_indices" ||
        t == "hp_pattern_count" || t == "hp_pattern_first")
        return index < 2;
    if (index != 1)
        return false;
    if (t == "hp_typed_where" || t == "hp_empty_guard" || t == "hp_length" || t == "hp_shape" ||
        t == "hp_transposed_length")
        return true;
    if (expansion_call(t) || sparse_expansion(t) || binary_call(t))
        return true;
    if (slice_producer(t) || t == "hp_record_reduce" || t == "hp_step_reduce" || t == "hp_byte_rank" ||
        t == "hp_ascii_rank" || t == "hp_convert_column" || t == "hp_represent" || t == "hp_widen" ||
        t == "hp_utf8_test" || t == "hp_utf8_guard" || t == "hp_utf8")
        return true;
    if (t.starts_with("hp_transposed_"))
        t.remove_prefix(14);
    else if (t.starts_with("hp_"))
        t.remove_prefix(3);
    else
        return false;
    if (!t.starts_with("fold_") && !t.starts_with("tree_") && !t.starts_with("scan_"))
        return false;
    t.remove_prefix(5);
    return t == "add" || t == "mul" || t == "sub" || t == "min" || t == "max" || t == "and" || t == "or" ||
           t == "xor";
}
inline unsigned field_count(std::string_view target) {
    return target.size() == 11 && target.starts_with("hp_fields_") && target.back() >= '1' &&
                   target.back() <= '4'
               ? target.back() - '0'
               : 0;
}
// A field can borrow its owner's storage for the rest of the native
// frame if that handle cannot be retired, transferred or overwritten.
// Derive this set after all explicit lifetime operations are in place.
inline std::vector<bool> stable_records(const Function& fn) {
    std::vector<bool> stable(size_t(fn.values) + 1);
    stable[2] = stable[3] = true;
    for (const auto& op : fn.code) {
        const auto& t = op.target;
        if (op.action != Action::call || !op.result || op.result > fn.values)
            continue;
        stable[op.result] = field_count(t) || t == "hp_field" || t == "hp_read_field" || t == "hp_capture" ||
                            t == "hp_record" || t == "hp_call" || t == "hp_call_now" || t == "hp_perform" ||
                            t == "hp_io_now" || t == "hp_shared_now" || t == "hp_shared_value" ||
                            t == "hp_check" || t == "hp_seal_open";
    }
    for (const auto& op : fn.code) {
        const auto& t = op.target;
        if (t == "hp_retire" || t.starts_with("hp_reuse_") || t.starts_with("hp_bounds_reuse_") ||
            t.starts_with("hp_consume_") || t.starts_with("hp_tail_") || t == "hp_append_field" ||
            t == "hp_extend" || t == "hp_slot") {
            for (const auto& a : op.args)
                if (a.kind == Arg::Kind::value && a.bits <= fn.values)
                    stable[a.id()] = false;
        }
    }
    return stable;
}
inline bool array_handle(const Instruction& op) {
    // Each constructor returns an owned arena handle. In-place calls
    // transfer ownership from an input. Payloads can still be shared.
    const auto& t = op.target;
    return binary_call(t) || slice_producer(t) || segment_call(t) || segment_fold_call(t) || t == "hp_cut" ||
           t == "hp_pattern_indices" || t.starts_with("hp_reuse_") || t.starts_with("hp_bounds_reuse_") ||
           t.starts_with("hp_bitmap_") || t.starts_with("hp_perm_") || t == "hp_rank_up" ||
           t == "hp_rank_down" || t.starts_with("hp_run_") || t == "hp_key_plan" || t == "hp_key_rows" ||
           t == "hp_key_labels" || t.starts_with("hp_sample_") || t.starts_with("hp_chain_") ||
           t.starts_with("hp_bounds_filter_") || t == "hp_fill" || t == "hp_virtual_fill" ||
           t == "hp_virtual_represent" || t == "hp_virtual_select" || t.starts_with("hp_virtual_take") ||
           t.starts_with("hp_virtual_drop") || t == "hp_quantified" || t == "hp_exact_outer_sum" ||
           t == "hp_advance_integer" || t == "hp_advance_i32" || t.starts_with("hp_outer_") ||
           t.starts_with("hp_fixed_window_") || t.starts_with("hp_sliding_sum_") ||
           (t.starts_with("hp_window_") && t != "hp_window_kernel") || t == "hp_array_literal" ||
           t == "hp_stack" || t == "hp_perform" || t == "hp_io_now" || t == "hp_stateful" ||
           t == "hp_shared" || t == "hp_shared_now" || t == "hp_shared_value" || t == "hp_form_info" ||
           t == "hp_form_part" || t == "hp_accepts" || t == "hp_mix_as" || t == "hp_field_names" ||
           t == "hp_probe" || t == "hp_probe_exists" || t == "hp_probe_value" || t == "hp_dynamic_field" ||
           t == "hp_dynamic_focus" || t == "hp_select_field" || t == "hp_positions" || t == "hp_insert_up" ||
           t == "hp_insert_down" || sparse_expansion(t) || interval_lookup(t) || t == "hp_box_field" ||
           t == "hp_call" || t == "hp_call_now" || t == "hp_select" || t == "hp_take_rows" ||
           t == "hp_check" || t == "hp_iota" || t == "hp_repeat" || t.starts_with("hp_repeat_") ||
           t == "hp_block_shape" || t == "hp_reshape" || t == "hp_label" || t == "hp_reverse" ||
           t == "hp_drop" || t == "hp_take_reversed" || t == "hp_drop_reversed" || t == "hp_axes" ||
           t == "hp_rename_axes" || t == "hp_permute" || t == "hp_permute_twice" || t == "hp_transpose" ||
           t == "hp_rotate" || t == "hp_join" || t == "hp_columns" || t == "hp_checked_array" ||
           t.starts_with("hp_transposed_scan_") || t == "hp_widen" || t == "hp_digit_count" ||
           t == "hp_floor_ratio" || t == "hp_ceil_ratio" || t == "hp_convert_column" || t == "hp_represent" ||
           t == "hp_record_reduce" || t == "hp_step_reduce" || t == "hp_byte_rank" || byte_query_call(t) ||
           t == "hp_typed_where" || t == "hp_ascii_rank" || t == "hp_consume_take" ||
           t == "hp_consume_drop" || t == "hp_consume_join" || t == "hp_tail_join" || t == "hp_update" ||
           t == "hp_tail_update" || t == "hp_consume_update" || t == "hp_update_at" ||
           t == "hp_tail_update_at" || t == "hp_consume_update_at" || t == "hp_ravel" || t == "hp_order_up" ||
           t == "hp_order_down" || t == "hp_sum_products" || t == "hp_integer_products" ||
           t == "hp_quotient_total" || t == "hp_bounded_matrix" || t.starts_with("hp_pick_filter_") ||
           t.starts_with("hp_indices_") || t.starts_with("hp_slice_indices_") ||
           t.starts_with("hp_bounds_indices_") || t == "hp_take" || t.starts_with("hp_partial_") ||
           t.starts_with("hp_slice_filter_") || t.starts_with("hp_dense_");
}
} // namespace hap::ir
