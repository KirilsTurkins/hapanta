#include "ir/program.hpp"
#include "ir/specialization.hpp"
#include "common/result_tags.hpp"
#include "common/sparse_layout.hpp"
#include "ir/captures.hpp"
#include "common/text_blocks.hpp"
#include "common/text_map.hpp"
#include "common/form_info.hpp"
#include "ir/handles.hpp"
#include "common/polynomial.hpp"
#include "common/record_columns.hpp"
#include "common/host_calls.hpp"
#include "common/launch_io.hpp"

#include <algorithm>
#include <bit>
#include <set>
#include <utility>
#include <stdexcept>

namespace hap::ir {
namespace {
[[noreturn]] void reject(const std::string& symbol, const std::string& issue) {
    throw std::logic_error("invalid IR in " + symbol + "  " + issue);
}
// Ownership is a linear property of the emitted calls. The final use
// of a writable handle can transfer it to a result, followed only by
// that result's cleanup call. A borrowed function argument never owns
// its storage. The runtime also checks sharing through records or views.
class Handles {
    struct Slot {
        bool owned = false;
        Id moved = 0;
        bool slice = false;
    };
    std::vector<Slot> slots;

  public:
    explicit Handles(size_t count) : slots(count) {}

    void check(const Instruction& op, const std::string& symbol) {
        const auto& t = op.target;
        const bool retire = t == "hp_retire";
        for (size_t i = 0; i < op.args.size(); ++i) {
            const auto& a = op.args[i];
            if (a.kind != Arg::Kind::value)
                continue;
            if (slots[a.id()].slice && !(retire && op.action == Action::call) &&
                (op.action != Action::call || !reads_slice(t, i)))
                reject(symbol, "borrowed slice escaped or passed to a writable operation " + t +
                                   " argument " + std::to_string(i + 1));
            const auto owner = slots[a.id()].moved;
            if (owner && !(retire && i && owner == op.args[0].id()))
                reject(symbol, "use of transferred array handle");
        }
        if (op.action != Action::call)
            return;
        auto transfer = [&](unsigned arg) {
            const auto& a = op.args[arg];
            if (a.kind != Arg::Kind::value || !slots[a.id()].owned || slots[a.id()].moved == op.result)
                reject(symbol, "transfer of borrowed or duplicate handle");
            slots[a.id()].moved = op.result;
        };
        if (retire) {
            if (op.args[0].kind != Arg::Kind::value || op.args[1].kind != Arg::Kind::value)
                reject(symbol, "invalid array cleanup");
            const auto forward = op.args[0].id();
            for (unsigned i = 1; i < 4; ++i) {
                if (op.args[i].kind == Arg::Kind::null)
                    continue;
                if (op.args[i].id() == forward)
                    reject(symbol, "cleanup aliases result");
                transfer(i);
                slots[op.args[i].id()].owned = false;
            }
            // Cleanup hands on a single live name. The old result
            // and its consumed inputs can never be retired again.
            slots[op.result].owned = slots[forward].owned;
            slots[op.result].slice = slots[forward].slice;
            slots[forward] = {false, op.result};
        } else {
            if (t == "hp_tail_join" || t == "hp_tail_update" || t == "hp_tail_update_at") {
                const auto input = op.args[t == "hp_tail_join" ? 0 : 1].id();
                if (input != 2 && input != 3)
                    reject(symbol, "not a tail loop argument");
                slots[input].moved = op.result;
            } else if (t == "hp_consume_join")
                transfer(0);
            else if (t == "hp_consume_take" || t == "hp_consume_drop" || t == "hp_consume_update" ||
                     t == "hp_consume_update_at")
                transfer(1);
            else if (t.starts_with("hp_reuse_left_") || t.starts_with("hp_reuse_three_left_"))
                transfer(0);
            else if (t.starts_with("hp_reuse_three_last_"))
                transfer(4);
            else if (t.starts_with("hp_reuse_") || t.starts_with("hp_bounds_reuse_")) {
                transfer(1);
                if (t.starts_with("hp_reuse_both_"))
                    transfer(0);
            }
            slots[op.result].owned = array_handle(op);
            slots[op.result].slice = slice_producer(t);
        }
    }
};

void kernel(const Kernel& k) {
    if (k.replay_first && (k.algorithm != Algorithm::map || !k.guarded() || k.visible || k.broadcast ||
                           k.third != Third::none || (k.type != Element::f32 && k.type != Element::f64)))
        reject(k.symbol, "invalid guarded map replay");
    if (k.algorithm == Algorithm::swap_bytes) {
        if (k.type != Element::u8 || !k.monad || k.visible || k.third != Third::none || k.broadcast ||
            k.width || !k.nodes.empty() || k.combine != Combine::single)
            reject(k.symbol, "invalid private byte order kernel");
        return;
    }
    if (k.algorithm == Algorithm::flags && k.type != Element::u8)
        reject(k.symbol, "unsupported flag materialization");
    if (k.type == Element::u8 && ((k.algorithm != Algorithm::matches && k.algorithm != Algorithm::flags) ||
                                  k.combine != Combine::single || k.visible))
        reject(k.symbol, "unsupported byte kernel");
    if (k.third != Third::none &&
        (k.monad || k.type == Element::i32 || k.visible || (k.third == Third::scalar && !k.broadcast) ||
         (k.algorithm != Algorithm::map && k.algorithm != Algorithm::sum && k.algorithm != Algorithm::tree)))
        reject(k.symbol, "invalid third input");
    if (k.broadcast &&
        (k.monad || (k.type == Element::i32 && (k.visible || k.algorithm != Algorithm::map)) ||
         (k.algorithm != Algorithm::map && k.algorithm != Algorithm::sum && k.algorithm != Algorithm::tree &&
          !k.extreme() && k.algorithm != Algorithm::outer_sum && k.algorithm != Algorithm::axis_sum &&
          k.algorithm != Algorithm::axis_scan)))
        reject(k.symbol, "invalid scalar broadcast");
    if (k.algorithm == Algorithm::filter || k.algorithm == Algorithm::count ||
        k.algorithm == Algorithm::matches || k.algorithm == Algorithm::flags) {
        if (k.visible && k.algorithm == Algorithm::matches)
            reject(k.symbol, "private selection mask");
        if (k.monad || !k.nodes.empty() || k.predicate > Predicate::ge || k.second > Predicate::ge ||
            k.combine > Combine::different || (k.visible && k.combine != Combine::single))
            reject(k.symbol, "invalid filter ABI");
        return;
    }
    if (k.combine != Combine::single)
        reject(k.symbol, "unexpected second predicate");
    if (k.algorithm == Algorithm::checked_sum || k.algorithm == Algorithm::checked_scan) {
        if (!k.monad || !k.nodes.empty() || k.type != Element::i32)
            reject(k.symbol, "invalid checked reduction");
        return;
    }
    if (k.algorithm == Algorithm::bounded_matrix) {
        if (k.type != Element::i32 || k.monad || !k.nodes.empty() || k.visible)
            reject(k.symbol, "unsafe bounded matrix");
        return;
    }
    if (k.type == Element::i32 && k.algorithm != Algorithm::map)
        reject(k.symbol, "unsupported checked reduction");
    if (k.algorithm == Algorithm::matrix) {
        if (k.monad || !k.nodes.empty())
            reject(k.symbol, "invalid matrix ABI");
        return;
    }
    if (k.algorithm == Algorithm::row_sum && !k.row_expression())
        reject(k.symbol, "invalid row expression");
    if (k.algorithm == Algorithm::weighted_rows && (k.visible || k.monad || !k.row_expression()))
        reject(k.symbol, "invalid weighted rows");
    if (k.algorithm == Algorithm::outer_sum &&
        (!k.broadcast || k.visible || k.nodes.size() < 3 || k.nodes[0].op != Op::left ||
         k.nodes[1].op != Op::right || k.needs_fma()))
        reject(k.symbol, "invalid outer sum");
    if (k.algorithm == Algorithm::sliding_sum &&
        (!k.monad || k.width || k.nodes.size() != 1 || k.nodes[0].op != Op::right || k.visible))
        reject(k.symbol, "invalid sliding sum");
    if (k.algorithm == Algorithm::iterate && (!k.monad || k.width || k.needs_fma() || k.needs_avx2()))
        reject(k.symbol, "invalid repeated map");
    const bool window = k.algorithm == Algorithm::window;
    if (window) {
        if (!k.monad || !k.width || k.width > 64 || k.nodes.size() != 2 * k.width - 1 ||
            k.result != 2 * k.width - 2 || k.nodes[0] != Term{Op::right})
            reject(k.symbol, "invalid window extent");
        // Adjacent register slices implement the ordered sum and may
        // bypass the general producer. Prove the exact graph first.
        for (unsigned j = 1; j < k.width; ++j) {
            if (k.nodes[2 * j - 1] != Term{Op::right, 0, 0, j} ||
                k.nodes[2 * j] != Term{Op::add, 2 * j - 2, 2 * j - 1})
                reject(k.symbol, "invalid window expression");
        }
    }
    if (k.result >= k.nodes.size() || k.nodes.size() > 4096)
        reject(k.symbol, "invalid result or graph size");
    if (k.type == Element::i32 && k.sites.size() != k.nodes.size())
        reject(k.symbol, "incomplete fault table");
    for (size_t i = 0; i < k.nodes.size(); ++i) {
        const auto& t = k.nodes[i];
        if (t.op == Op::left && k.monad)
            reject(k.symbol, "missing left argument");
        if (k.algorithm == Algorithm::iterate && t.op == Op::right && i)
            reject(k.symbol, "iteration state must be the initial term");
        if (t.op == Op::third && k.third == Third::none)
            reject(k.symbol, "missing third input");
        if (t.op == Op::left || t.op == Op::right || t.op == Op::third) {
            if (t.bits >= (window ? k.width : 1))
                reject(k.symbol, "input load out of range");
        } else if (t.op != Op::literal) {
            if (t.a >= i || (arity(t.op) >= 2 && t.b >= i) || (arity(t.op) == 3 && t.c >= i))
                reject(k.symbol, "unordered terms");
            if ((t.op == Op::shift_left || t.op == Op::shift_right) &&
                (!t.bits || t.bits >= (k.type == Element::f32 ? 32u : 64u)))
                reject(k.symbol, "invalid field shift");
            if (k.type == Element::i32 && !integer_operation(t.op))
                reject(k.symbol, "unsupported checked operation");
            if (k.type != Element::i32 && (t.op == Op::sign || t.op == Op::bit_not ||
                                           (t.op >= Op::bit_and && t.op <= Op::bit_xor) || t.op > Op::fma))
                reject(k.symbol, "unsupported floating operation");
        }
    }
}

void checked_sites(const Instruction& op, const Kernel& k) {
    auto data = std::string_view(op.args[3].text);
    auto field = [&](bool required) {
        const auto end = data.find('\0');
        if (end == data.npos || required != (end != 0))
            reject(k.symbol, "bad checked site table");
        data.remove_prefix(end + 1);
    };
    field(true);
    field(!op.target.starts_with("hp_chain_map_"));
    bool checked = false;
    for (auto& node : k.nodes) {
        field(node.op > Op::literal);
        checked |= node.op > Op::literal;
    }
    if (!data.empty() || !checked)
        reject(k.symbol, "invalid checked expression");
}

void boundary(const Instruction& op) {
    using K = Arg::Kind;
    const auto& t = op.target;
    const auto a = op.args[0].kind, b = op.args[1].kind, data = op.args[2].kind;
    const auto site = op.args[3].kind;
    if (t.starts_with("hp_dense_") || t.starts_with("hp_reuse_") || t.starts_with("hp_outer_map_") ||
        t.starts_with("hp_outer_sum_") || t.starts_with("hp_mask_") || t.starts_with("hp_selected_") ||
        t.starts_with("hp_indices_") || t.starts_with("hp_pick_") || t.starts_with("hp_sliding_sum_") ||
        t.starts_with("hp_fixed_window_") || t == "hp_bounded_matrix") {
        if (data != K::address || site != K::string)
            reject(t, "missing kernel or source location");
    } else if (binary_call(t)) {
        const bool pack = t == "hp_pack_little" || t == "hp_pack_swap";
        const bool swap = t == "hp_pack_swap" || t == "hp_decode_swap";
        if (a != (pack ? K::null : K::value) || b != K::value ||
            data != (swap                                               ? K::address
                     : t == "hp_decode_little"                          ? K::value
                     : (t == "hp_reinterpret" || t == "hp_utf8_points") ? K::string
                                                                        : K::null) ||
            site != K::string)
            reject(t, "invalid binary layout arguments");
        if (t == "hp_decode_little") {
            const auto& sites = op.args[3].text;
            const auto end = sites.find('\0');
            if (end == sites.npos || end == 0 || end + 1 == sites.size() || end != sites.rfind('\0'))
                reject(t, "invalid reverse and decode sites");
        }
    } else if (t == "hp_block_shape") {
        const auto& sites = op.args[3].text;
        if (a != K::value || b != K::value || data != K::immediate || op.args[2].bits > 1 ||
            site != K::string || std::count(sites.begin(), sites.end(), '\0') != 6)
            reject(t, "invalid derived matrix shape");
    } else if (t == "hp_update" || t == "hp_consume_update" || t == "hp_tail_update" || t == "hp_update_at" ||
               t == "hp_consume_update_at" || t == "hp_tail_update_at") {
        if (a != K::value || b != K::value || data != K::value || site != K::string ||
            (t != "hp_update" && t != "hp_update_at" &&
             (op.args[1].id() == op.args[0].id() || op.args[1].id() == op.args[2].id())))
            reject(t, "invalid structural update");
    } else if (t == "hp_tail_join" || t == "hp_consume_join" || t == "hp_consume_take" ||
               t == "hp_consume_drop") {
        if (a != K::value || b != K::value || data != K::null || site != K::string ||
            op.args[0].id() == op.args[1].id())
            reject(t, "invalid consuming array operation");
    } else if (slice_producer(t)) {
        const bool unary = t == "hp_borrow_ravel" || t == "hp_borrow_utf8";
        const bool select = t == "hp_borrow_select";
        if (a != (unary ? K::null : K::value) || b != K::value || data != (select ? K::string : K::null) ||
            site != K::string)
            reject(t, "invalid read-only slice arguments");
    } else if (interval_lookup(t)) {
        const auto& sites = op.args[3].text;
        const auto split = sites.find('\0');
        if (a != K::value || b != K::value || data != K::value || site != K::string || !split ||
            split == sites.npos || split + 1 == sites.size() || split != sites.rfind('\0'))
            reject(t, "invalid interval lookup");
    } else if (t == "hp_insert_up" || t == "hp_insert_down") {
        if (a != K::value || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid insertion boundary");
    } else if (t == "hp_widen") {
        if (a != K::null || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid exact integer expansion");
    } else if (t == "hp_show") {
        if (a != K::null || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid display arguments");
    } else if (t == "hp_utf8") {
        const auto& labels = op.args[2].text;
        if (a != K::null || b != K::value || data != K::string || site != K::string ||
            !ResultTags(labels).valid() || std::count(labels.begin(), labels.end(), '\0') != 1)
            reject(t, "invalid UTF-8 result tags");
    } else if (t == "hp_represent") {
        if (a != K::value || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid representation arguments");
    } else if (t == "hp_stateful") {
        if (a != K::value || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid stateful verb arguments");
    } else if (t == "hp_io_now") {
        const auto& name = op.args[0].text;
        if (a != K::string || b != K::value || data != K::string || site != K::string ||
            op.args[4].kind != K::null || op.args[5].kind != K::null || !launch_io::accepts(name))
            reject(t, "invalid immediate console or argument request");
    } else if (t == "hp_shared" || t == "hp_shared_now") {
        if ((a != K::null && a != K::value) || b != K::value ||
            data != (t == "hp_shared_now" ? K::string : K::null) || site != K::string)
            reject(t, "invalid shared cell arguments");
    } else if (t == "hp_raise" || t == "hp_raise_text") {
        if (a != K::null || b != (t == "hp_raise" ? K::value : K::string) || data != K::null ||
            site != K::string)
            reject(t, "invalid fault arguments");
    } else if (t == "hp_bind_extents") {
        if ((a != K::null && a != K::value) || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid dimension binding");
    } else if (t == "hp_typed_where" || t == "hp_form_info" || t == "hp_form_part" || t == "hp_accepts" ||
               t == "hp_mix_as") {
        if (a != (t == "hp_typed_where" || t == "hp_accepts" || t == "hp_mix_as" ? K::value : K::null) ||
            b != K::value ||
            (t == "hp_form_part" ? data != K::immediate || op.args[2].bits >= form_fields.size()
                                 : data != K::null) ||
            site != K::string)
            reject(t, "invalid form inspection");
    } else if (t == "hp_field_names" || t == "hp_probe" || t == "hp_probe_exists" || t == "hp_probe_value" ||
               t == "hp_dynamic_field" || t == "hp_dynamic_focus") {
        if (a != (t == "hp_field_names" ? K::null : K::value) || b != K::value || data != K::null ||
            site != K::string)
            reject(t, "invalid record access");
    } else if (t == "hp_named_field") {
        if ((a != K::null && a != K::value) || b != K::value || data != K::value || site != K::string)
            reject(t, "invalid computed field");
    } else if (t == "hp_axes" || t == "hp_rename_axes" || t == "hp_permute") {
        if (a != (t == "hp_axes" ? K::null : K::value) || b != K::value || data != K::null ||
            site != K::string)
            reject(t, "invalid axis operation");
    } else if (t == "hp_permuted_shape" || t == "hp_permuted_length" || t == "hp_permuted_axes") {
        if ((a != K::value && a != K::null) || b != K::value || data != K::string || site != K::string)
            reject(t, "invalid permutation metadata query");
    } else if (t == "hp_permute_twice") {
        if ((a != K::value && a != K::null) || b != K::value || (data != K::value && data != K::null) ||
            site != K::string || std::count(op.args[3].text.begin(), op.args[3].text.end(), '\0') != 1)
            reject(t, "invalid composed axis orders");
    } else if (t == "hp_capture") {
        if (a != K::value || op.args[0].id() != 1 || (b != K::null && b != K::immediate) ||
            data != K::string || site != K::string)
            reject(t, "invalid closure field");
    } else if (t == "hp_utf8_test" || t == "hp_utf8_guard" || t == "hp_empty_guard") {
        if (a != K::null || b != K::value || data != K::immediate || op.args[2].bits > 1 || site != K::string)
            reject(t, "invalid validation test");
    } else if (t == "hp_same_guard" || t == "hp_different_guard") {
        if (a != K::value || b != K::value || data != K::string || site != K::string)
            reject(t, "invalid comparison guard");
    } else if (t == "hp_pattern_indices" || t == "hp_pattern_count" || t == "hp_pattern_first" ||
               t == "hp_cut") {
        if (a != K::value || b != K::value || data != (t == "hp_cut" ? K::null : K::string) ||
            site != K::string)
            reject(t, "invalid pattern or data");
    } else if (t == "hp_first_duplicate") {
        if ((a != K::null && a != K::value) || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid first duplicate query");
    } else if (t == "hp_select_field" || t == "hp_positions") {
        if (a != K::value || b != K::value || data != K::string || site != K::string ||
            (t == "hp_select_field" &&
             (op.args[2].text.empty() ||
              std::count(op.args[3].text.begin(), op.args[3].text.end(), '\0') != 1)))
            reject(t, "invalid search projection");
    } else if (t == "hp_box_field") {
        if (a != K::value || b != K::value || data != K::string || op.args[2].text.empty() ||
            site != K::string)
            reject(t, "invalid boxed field projection");
    } else if (t == "hp_append_lookup") {
        if (a != K::value || op.args[0].id() != 2 || b != K::value || data != K::null || site != K::string)
            reject(t, "invalid growing index arguments");
    } else if (t == "hp_index_rule") {
        if (a != K::value || b != K::value || data != K::immediate || op.args[2].bits > 1 ||
            site != K::string)
            reject(t, "invalid captured key index");
    } else if (t == "hp_column_rule") {
        if (a != K::value || b != K::string || data != K::immediate || site != K::string ||
            op.args[2].bits != op.args[1].text.size() || !decode_columns(op.args[1].text))
            reject(t, "invalid record column layout");
    } else if (t == "hp_device_rule") {
        if (a != K::value || b != K::address || data != K::null || site != K::string)
            reject(t, "invalid GPU map binding");
    } else if (t == "hp_word_kernel") {
        if (a != K::value || b != K::address || data != K::string || site != K::string)
            reject(t, "incomplete word map specialization");
    } else if (t == "hp_byte_kernel" || t == "hp_countdown_kernel") {
        if (a != K::value || b != K::address || data != K::immediate || site != K::string)
            reject(t, "incomplete cell specialization");
    } else if (t == "hp_sum_kernel" || t == "hp_tree_kernel" || t == "hp_window_kernel" ||
               t == "hp_matrix_kernel" || t == "hp_specialize" || t == "hp_guarded_map") {
        if (a != K::value || b != K::address || site != K::string)
            reject(t, "incomplete specialization");
    } else if (t == "hp_advance_integer" || t == "hp_advance_delta" || t == "hp_advance_i32") {
        const auto coefficient = [](const Arg& x) {
            return x.kind == K::immediate && std::in_range<int32_t>(std::bit_cast<int64_t>(x.bits));
        };
        bool valid = a == K::value && site == K::string;
        if (t == "hp_advance_delta")
            valid &= coefficient(op.args[1]) && data == K::null;
        else if (t == "hp_advance_integer")
            valid &= b == K::value && coefficient(op.args[2]) && coefficient(op.args[4]);
        else {
            auto delta = std::bit_cast<int64_t>(op.args[4].bits);
            valid &= b == K::value && data == K::address && op.args[4].kind == K::immediate &&
                     delta >= INT32_MIN && delta <= int64_t{INT32_MAX} + 1 && op.args[5].kind == K::string &&
                     !op.args[5].text.empty();
        }
        if (!valid)
            reject(t, "invalid integer iteration");
    } else if (t == "hp_quantified" || t == "hp_exact_outer_sum") {
        if (a != K::value || b != K::value || data != K::string || site != K::string)
            reject(t, "invalid table arguments");
        const auto mode = std::string_view(op.args[2].text);
        if (t == "hp_exact_outer_sum") {
            if (mode != "mul" && mode != "add" && mode != "sub" && mode != "rsub")
                reject(t, "invalid exact reduction");
        } else {
            if (mode.size() != 5)
                reject(t, "invalid quantified operation");
            const auto fold = mode.substr(0, 3), predicate = mode.substr(3);
            const bool equality = predicate == "eq" || predicate == "ne";
            if ((fold != "any" && fold != "all" && !(fold == "odd" && equality)) ||
                (!equality && predicate != "lt" && predicate != "le" && predicate != "gt" &&
                 predicate != "ge"))
                reject(t, "invalid quantified operation");
        }
    } else if (t == "hp_sample_range") {
        if (a != K::immediate || op.args[0].bits < 2 || op.args[0].bits > series_limit + 1 || b != K::value ||
            site != K::string)
            reject(t, "invalid sample width");
    } else if (t == "hp_sample_extent") {
        if (a != K::value || b != K::value || data != K::immediate || op.args[2].bits > 1 ||
            site != K::string)
            reject(t, "invalid sample segment bounds");
    } else if (t == "hp_sample_gather" || t == "hp_take_rows" || t == "hp_sample_take_rows") {
        const auto axis = t == "hp_sample_take_rows" ? K::value : K::string;
        if (a != K::value || b != K::value || data != axis || site != K::string)
            reject(t, "invalid bounded or affine gather");
    } else if (t.starts_with("hp_sample_")) {
        const bool pair = t == "hp_sample_select" || t == "hp_sample_take" || t == "hp_sample_drop" ||
                          t == "hp_sample_take_reversed" || t == "hp_sample_drop_reversed";
        const bool valid = (t == "hp_sample_reverse" || t == "hp_sample_sum") && a == K::null;
        if (!(valid || ((pair || t == "hp_sample_sum") && a == K::value)) || b != K::value ||
            data != K::value || site != K::string)
            reject(t, "invalid polynomial arguments");
    }
}

// Replication plans are an internal representation. Only calls which
// understand one may observe it. hp_retire forwards the first argument
// and merely drops the handles in its remaining arguments.
bool bitmap_value(const Instruction& op, const std::vector<uint8_t>& plans) {
    using K = Arg::Kind;
    const auto& t = op.target;
    const auto is_plan = [&](size_t i) {
        const auto& arg = op.args[i];
        return arg.kind == K::value && plans[arg.id()];
    };
    if (t == "hp_retire" && op.action == Action::call)
        return is_plan(0);
    const bool build = t.starts_with("hp_bitmap_build_");
    const bool binary = t == "hp_bitmap_and" || t == "hp_bitmap_or" || t == "hp_bitmap_xor";
    const bool unary = t == "hp_bitmap_not";
    const bool axis = t == "hp_bitmap_any" || t == "hp_bitmap_all" || t == "hp_bitmap_odd";
    const bool pick = t == "hp_bitmap_sum" || t == "hp_bitmap_filter" || t == "hp_bitmap_tally";
    const bool read = t == "hp_bitmap_count" || t == "hp_bitmap_indices";
    const bool right = binary || unary || axis || pick || read;
    if (is_plan(0) != binary || is_plan(1) != right)
        reject(t, "packed mask escapes");
    for (size_t j = 2; j < op.args.size(); ++j)
        if (is_plan(j))
            reject(t, "unexpected packed mask");
    if (!t.starts_with("hp_bitmap_"))
        return false;
    const auto data = build ? K::address : axis || t == "hp_bitmap_sum" ? K::string : K::null;
    if ((!right && !build) || op.action != Action::call || op.args[1].kind != K::value ||
        op.args[0].kind != (build || pick || binary ? K::value : K::null) || op.args[2].kind != data ||
        op.args[3].kind != K::string)
        reject(t, "invalid packed mask operation");
    return build || binary || unary;
}

enum class Repeated { plain, records, inputs };
Repeated repeat_value(const Instruction& op, const std::vector<Repeated>& plans) {
    using K = Arg::Kind;
    const auto& t = op.target;
    const auto plan = [&](size_t i) {
        const auto& arg = op.args[i];
        return arg.kind == K::value ? plans[arg.id()] : Repeated::plain;
    };
    if (t == "hp_retire" && op.action == Action::call)
        return plan(0);
    const bool field = t == "hp_repeat_field", each = t == "hp_repeat_each";
    const bool source = t == "hp_repeat_records" || t == "hp_repeat_inputs";
    if (plan(0) != (field ? Repeated::records : Repeated::plain) ||
        plan(1) != (each ? Repeated::inputs : Repeated::plain))
        reject(t, "repeated input escapes");
    for (size_t j = 2; j < op.args.size(); ++j)
        if (plan(j) != Repeated::plain)
            reject(t, "unexpected repeated input");
    if (!source && !field && !each)
        return Repeated::plain;
    if (op.action != Action::call || op.args[0].kind != (each ? K::null : K::value) ||
        op.args[1].kind != (field ? K::null : K::value) ||
        op.args[2].kind != (field  ? K::string
                            : each ? K::value
                                   : K::null) ||
        op.args[3].kind != K::string)
        reject(t, "invalid repeated input");
    if (source)
        return t == "hp_repeat_records" ? Repeated::records : Repeated::inputs;
    return Repeated::plain;
}

enum class Ordering { value, full, ends };
Ordering permutation_value(const Instruction& op, const std::vector<Ordering>& plans) {
    using K = Arg::Kind;
    const auto& t = op.target;
    const auto kind = [&](size_t i) {
        const auto& arg = op.args[i];
        return arg.kind == K::value ? plans[arg.id()] : Ordering::value;
    };
    if (t == "hp_retire" && op.action == Action::call)
        return kind(0);
    const auto is_plan = [&](size_t i) { return kind(i) != Ordering::value; };
    if (kind(0) == Ordering::ends ||
        (kind(1) == Ordering::ends && t != "hp_perm_take" && t != "hp_perm_length"))
        reject(t, "partial permutation used as a full grade");
    const bool inverse = t == "hp_perm_inverse" || t == "hp_perm_reversed_inverse";
    const bool build = t == "hp_perm_up" || t == "hp_perm_down";
    const bool summary = t == "hp_grade_length" || t == "hp_grade_sum";
    const bool left = t == "hp_perm_read" || t == "hp_perm_compose";
    const bool select = left || t == "hp_perm_gather" || t == "hp_perm_take";
    const bool right = inverse || (select && t != "hp_perm_read") || t == "hp_rank_up" ||
                       t == "hp_rank_down" || t == "hp_perm_length";
    if (is_plan(0) != left || is_plan(1) != right)
        reject(t, "permutation escapes");
    for (size_t j = 2; j < op.args.size(); ++j)
        if (is_plan(j))
            reject(t, "unexpected permutation");
    if (t == "hp_perm_ends_up" || t == "hp_perm_ends_down") {
        if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
            (op.args[2].kind != K::value && op.args[2].kind != K::null) || op.args[3].kind != K::string)
            reject(t, "invalid partial permutation");
        return Ordering::ends;
    }
    if (!build && !summary && !left && !right)
        return Ordering::value;
    if (op.action != Action::call || op.args[1].kind != K::value ||
        op.args[0].kind != (select ? K::value : K::null) ||
        op.args[2].kind != (select ? K::string : K::null) || op.args[3].kind != K::string)
        reject(t, "invalid permutation consumer");
    return build || inverse ? Ordering::full : Ordering::value;
}

bool run_value(const Instruction& op, const std::vector<uint8_t>& plans) {
    using K = Arg::Kind;
    const auto& t = op.target;
    const auto is_plan = [&](size_t i) {
        const auto& arg = op.args[i];
        return arg.kind == K::value && plans[arg.id()];
    };
    if (t == "hp_retire" && op.action == Action::call)
        return is_plan(0);
    const bool left = is_plan(0), right = is_plan(1);
    for (size_t j = 2; j < op.args.size(); ++j)
        if (is_plan(j))
            reject(t, "unexpected replication plan");
    if (op.action != Action::call || !t.starts_with("hp_run_")) {
        if (left || right)
            reject(t, "replication plan escapes");
        return false;
    }
    const auto a = op.args[0].kind;
    const bool fold =
        t == "hp_run_fold_add" || t == "hp_run_tree_add" || t == "hp_run_fold_min" || t == "hp_run_fold_max";
    if (op.args[3].kind != K::string || op.args[2].kind != (fold ? K::string : K::null) ||
        op.args[1].kind != K::value || (a != K::value && a != K::null))
        reject(t, "incomplete replication operation");
    if (fold && !left && right && (t != "hp_run_tree_add" || a == K::null))
        return false;
    if ((t == "hp_run_length" || t == "hp_run_shape") && a == K::null && right)
        return false;
    if (t == "hp_run_repeat" && a == K::value && !left && !right)
        return true;
    if (t == "hp_run_check" && left && !right)
        return true;
    if ((t == "hp_run_abs" || t == "hp_run_neg") && a == K::null && right)
        return true;
    if ((t == "hp_run_add" || t == "hp_run_sub" || t == "hp_run_mul" || t == "hp_run_div" ||
         t == "hp_run_min" || t == "hp_run_max") &&
        a == K::value && (left || right))
        return true;
    reject(t, "invalid replication inputs");
}

bool projection_call(const std::string& target) {
    return target.starts_with("hp_dense_project_") || target.starts_with("hp_reuse_project_");
}

struct Symbols {
    std::set<std::string, std::less<>> devices;
    std::set<std::string, std::less<>> functions;
    std::map<std::string, const Specialization*, std::less<>> specializations;
    std::map<std::string, const Kernel*, std::less<>> kernels;
    std::map<std::string, const ByteMap*, std::less<>> bytes;
    std::map<std::string, const Recurrence*, std::less<>> loops;

    void reference(const Instruction& ins, size_t index) const {
        const auto& name = ins.args[index].text;
        const auto& target = ins.target;
        if (target.starts_with("hp_try_")) {
            const auto plan = specializations.find(name);
            if (index != 2 || plan == specializations.end() || target != plan->second->entry() ||
                ins.args[4].bits != plan->second->layout() ||
                ins.args[0].kind != (plan->second->dyad() ? Arg::Kind::value : Arg::Kind::null))
                reject(name, "invalid native specialization reference");
            const auto info = plan->second->metadata();
            if (ins.args[5].kind != (info.empty() ? Arg::Kind::null : Arg::Kind::string) ||
                ins.args[5].text != info)
                reject(name, "inconsistent native specialization layout");
            return;
        }
        if (target == "hp_edit_cycle" && index == 4) {
            auto k = bytes.find(name);
            if (k == bytes.end() || k->second->visible ||
                (k->second->mode != ByteMode::guarded && k->second->mode != ByteMode::value))
                reject(name, "invalid byte update kernel");
            return;
        }
        if ((target == "hp_cycle" || target == "hp_edit_cycle" || target == "hp_edit_member" ||
             target == "hp_indexed_cycle") &&
            (index == 4 || index == 5)) {
            if (!functions.contains(name))
                reject(name, "missing loop body");
            return;
        }
        if (sparse_expansion(target)) {
            const auto layout = SparseLayout::read(ins.args[5].bits);
            if (index != 4 || !functions.contains(name) || !layout.valid() ||
                layout.encode() != ins.args[5].bits)
                reject(name, "invalid sparse mapper or capture layout");
            return;
        }
        if ((target == "hp_function" || target.starts_with("hp_rule_") || target == "hp_test") &&
            index == 0) {
            if (!functions.contains(name))
                reject(name, "missing function");
            return;
        }
        if (target == "hp_system" || target == "hp_system_now" || target == "hp_system_widen" ||
            target == "hp_system_project") {
            auto* api = host::get(ins.args[4].bits);
            if (index != 2 || !api || name != api->symbol)
                reject(name, "invalid operating system import");
            return;
        }
        if (target == "hp_device_rule") {
            if (index != 1 || !devices.contains(name))
                reject(name, "missing GPU map");
            return;
        }
        if (target == "hp_word_kernel") {
            auto k = loops.find(name);
            if (index != 1 || k == loops.end() || !k->second->shape.mapping() ||
                ins.args[2].text != k->second->layout())
                reject(name, "invalid word map layout");
            return;
        }
        if (target == "hp_record_reduce" || target == "hp_segment_record") {
            auto k = loops.find(name);
            if (index != 4 || k == loops.end() || !k->second->record() ||
                ins.args[5].text != k->second->layout())
                reject(name, "invalid record recurrence layout");
            if (target == "hp_segment_record") {
                const auto& fields = k->second->fields;
                const auto& plan = ins.args[3].text;
                const auto offset = fields.size() * 8;
                if (k->second->shape.scan || plan.size() < offset + 3 || !plan[offset] || !plan.back() ||
                    std::count(plan.begin() + offset, plan.end(), '\0') != 1)
                    reject(name, "invalid record fold seed or source locations");
                for (size_t j = 0; j < fields.size(); ++j) {
                    const auto type = fields[j].type;
                    const auto width = scalar_width(type);
                    const auto begin = plan.data() + j * 8;
                    const char fill = signed_scalar(type) && (begin[width - 1] & 0x80) ? char(-1) : char(0);
                    if ((type == Scalar::flag && static_cast<unsigned char>(*begin) > 1) ||
                        !std::all_of(begin + width, begin + 8, [&](char c) { return c == fill; }))
                        reject(name, "invalid record fold seed extension");
                }
            }
            return;
        }
        if (target == "hp_step_reduce" || target == "hp_segment_fold" || target == "hp_countdown_kernel") {
            const bool counter = target == "hp_countdown_kernel";
            auto k = loops.find(name);
            if (index != (counter ? 1u : 4u) || k == loops.end() || k->second->record() ||
                k->second->shape.mapping() || k->second->shape.countdown != counter ||
                (target == "hp_segment_fold" && k->second->shape.scan) ||
                ins.args[counter ? 2 : 5].bits != k->second->shape.encode())
                reject(name, "invalid recurrence reference or scalar forms");
            return;
        }
        if (expansion_call(target)) {
            auto k = bytes.find(name);
            if (index != 4 || k == bytes.end() || k->second->mode != ByteMode::expansion ||
                ((target.ends_with("_text") || target.ends_with("_decode")) && !k->second->ascii_fields()) ||
                ins.args[5].bits != k->second->dimensions())
                reject(name, "invalid byte expansion");
            return;
        }
        if (target == "hp_block_text") {
            auto k = bytes.find(name);
            if (index != 1 || k == bytes.end() || !k->second->ascii_fields() ||
                ins.args[4].bits != k->second->dimensions() ||
                !TextBlocks{ByteShape::read(ins.args[4].bits)}.valid(ins.args[2].text))
                reject(name, "invalid encoded block layout");
            return;
        }
        if (target == "hp_byte_rank" || target == "hp_byte_kernel" || target == "hp_ascii_rank") {
            const bool rank = target != "hp_byte_kernel";
            auto k = bytes.find(name);
            if (index != (rank ? 2u : 1u) || k == bytes.end() ||
                (rank && k->second->mode != ByteMode::fields) || k->second->mode == ByteMode::expansion ||
                k->second->mode == ByteMode::guarded ||
                (target == "hp_ascii_rank" && !k->second->ascii_fields()) ||
                ins.args[rank ? 4 : 2].bits != k->second->dimensions())
                reject(name, "invalid byte map reference or cell dimensions");
            return;
        }
        auto it = kernels.find(name);
        if (it == kernels.end())
            reject(name, "missing kernel");
        const auto& k = *it->second;
        if (target == "hp_pack_swap" || target == "hp_decode_swap" || k.algorithm == Algorithm::swap_bytes) {
            if (index != 2 || k.algorithm != Algorithm::swap_bytes ||
                (target != "hp_pack_swap" && target != "hp_decode_swap"))
                reject(name, "invalid byte order kernel reference");
            return;
        }
        if (filtered_segment(target)) {
            const auto& spec = ins.args[3].text;
            if (index < 4 || spec.size() < 4 || k.type != Element::u8 || k.algorithm != Algorithm::matches ||
                k.predicate != ByteThreshold::read(spec.data() + 2 * (index - 4)).test)
                reject(name, "invalid partition mask predicate");
            return;
        }
        if (byte_query_call(target) || k.type == Element::u8) {
            const auto query = ByteQuery::read(ins.args[4].bits);
            if (!byte_query_call(target) || (target != "hp_byte_query" && query.use != ByteUse::positions) ||
                k.type != Element::u8 || index != 2 || query.test != k.predicate ||
                (query.use == ByteUse::flags) != (k.algorithm == Algorithm::flags) || !query.valid() ||
                query.encode() != ins.args[4].bits)
                reject(name, "invalid byte predicate or consumer");
            return;
        }
        if (target == "hp_column_map") {
            auto formula = ColumnFormula::read(ins.args[2].text);
            auto type = k.type == Element::i32 ? "i32" : k.type == Element::f32 ? "f32" : "f64";
            if (index != 1 || !formula || k.type == Element::u8 || k.algorithm != Algorithm::map ||
                k.visible || k.broadcast || k.third != Third::none ||
                k.monad != (formula->inputs.size() == 1) || formula->type != type)
                reject(name, "invalid column map kernel or scalar type");
            return;
        }
        const bool sum = k.algorithm == Algorithm::dot || k.algorithm == Algorithm::sum;
        const bool tree = k.algorithm == Algorithm::tree;
        if (index >= 4 && projection_call(target)) {
            const auto main = kernels.find(ins.args[2].text);
            if (main == kernels.end())
                reject(name, "missing primary projection kernel");
            const auto& source = *main->second;
            if (k.algorithm != Algorithm::map || k.visible || k.monad || k.broadcast ||
                k.type != source.type ||
                k.third != (source.third == Third::none ? Third::none : Third::array) ||
                k.nodes != source.nodes || k.result != source.result)
                reject(name, "inconsistent projection tile");
            return;
        }
        if (target.starts_with("hp_rank_at_")) {
            const std::string type = k.type == Element::i32 ? "i32" : k.type == Element::f32 ? "f32" : "f64";
            if ((index != 2 && index != 4) || k.algorithm != Algorithm::count ||
                k.combine != Combine::single ||
                (target != "hp_rank_at_" + type && target != "hp_rank_at_back_" + type))
                reject(name, "invalid rank comparison kernel");
            return;
        }
        if (index == 4 && target.starts_with("hp_chain_")) {
            if (target.starts_with("hp_chain_sum_") && k.algorithm == Algorithm::checked_sum)
                return;
            if (target.starts_with("hp_chain_scan_") && k.algorithm == Algorithm::checked_scan)
                return;
            reject(name, "invalid chain reduction");
        }
        if (index == 1 && !k.broadcast && k.third == Third::none) {
            if (target == "hp_sum_kernel" && sum)
                return;
            if (target == "hp_tree_kernel" && tree)
                return;
            if (target == "hp_matrix_kernel" && k.algorithm == Algorithm::matrix)
                return;
            if (target == "hp_guarded_map" && k.algorithm == Algorithm::map && k.type != Element::i32 &&
                (k.replay_first ? ins.args[2].kind == Arg::Kind::immediate && ins.args[2].bits == 1
                                : ins.args[2].kind == Arg::Kind::null))
                return;
            if (target == "hp_specialize" && k.algorithm == Algorithm::map && !k.guarded())
                return;
            if (target == "hp_window_kernel" && k.algorithm == Algorithm::window &&
                ins.args[2].bits == k.width)
                return;
        } else if (index == 2) {
            std::string type = k.type == Element::i32 ? "i32" : k.type == Element::f32 ? "f32" : "f64";
            if ((target == "hp_outer_sum_" + type && k.algorithm == Algorithm::outer_sum) ||
                (target == "hp_outer_map_" + type && k.algorithm == Algorithm::map)) {
                if (!k.broadcast || k.third != Third::none || ins.args[0].kind != Arg::Kind::value ||
                    ins.args[1].kind != Arg::Kind::value)
                    reject(name, "invalid outer arguments");
                return;
            }
            if (target == "hp_advance_i32") {
                if (k.algorithm != Algorithm::map || !k.broadcast || k.type != Element::i32 ||
                    k.nodes.size() != 3 || k.result != 2 || k.nodes[0] != Term{Op::left} ||
                    k.nodes[1] != Term{Op::right} || k.nodes[2] != Term{Op::add, 0, 1})
                    reject(name, "invalid checked translation");
                return;
            }
            if (k.algorithm == Algorithm::iterate) {
                if (k.visible ||
                    (target != "hp_dense_iterate_" + type && target != "hp_reuse_iterate_" + type) ||
                    ins.args[0].kind != Arg::Kind::value || ins.args[1].kind != Arg::Kind::value)
                    reject(name, "invalid iteration arguments");
                return;
            }
            type = k.input_suffix() + type;
            if ((k.algorithm == Algorithm::sliding_sum && target == "hp_sliding_sum_" + type) ||
                (k.algorithm == Algorithm::window && target == "hp_fixed_window_" + type)) {
                const auto& width = ins.args[0];
                if (ins.args[1].kind != Arg::Kind::value ||
                    (k.width ? (width.kind != Arg::Kind::immediate || width.bits != k.width)
                             : width.kind != Arg::Kind::value))
                    reject(name, "invalid width or data");
                return;
            }
            if (ins.args[0].kind != (k.monad ? Arg::Kind::null : Arg::Kind::value) ||
                ins.args[1].kind != Arg::Kind::value)
                reject(name, "invalid kernel arguments");
            if (target.starts_with("hp_chain_") && k.type == Element::i32 && !k.visible &&
                k.algorithm == Algorithm::map &&
                (target == "hp_chain_map_" + type || target == "hp_chain_sum_" + type ||
                 target == "hp_chain_scan_" + type)) {
                checked_sites(ins, k);
                return;
            }
            if (target == "hp_bounded_matrix" && k.algorithm == Algorithm::bounded_matrix)
                return;
            if (projection_call(target)) {
                const bool triple = k.third != Third::none;
                if (k.type == Element::i32 || k.monad || k.visible ||
                    (k.algorithm != Algorithm::map && k.algorithm != Algorithm::sum))
                    reject(name, "invalid projected inputs");
                const std::string prefix = triple ? "hp_dense_project_three_" : "hp_dense_project_";
                if (target == prefix + (k.algorithm == Algorithm::map ? "map_" : "rows_") + type)
                    return;
                if (k.algorithm == Algorithm::map && target == "hp_reuse_" + prefix.substr(9) + "map_" + type)
                    return;
                reject(name, "inconsistent projection");
            }
            if (k.third != Third::none) {
                if (ins.args[4].kind != Arg::Kind::value)
                    reject(name, "missing third input");
                if (k.algorithm == Algorithm::map &&
                    (target == "hp_dense_three_map_" + type || target == "hp_reuse_three_map_" + type ||
                     (!k.broadcast && target == "hp_reuse_three_left_map_" + type) ||
                     (k.third == Third::array && target == "hp_reuse_three_last_map_" + type)))
                    return;
                if (sum && target == "hp_dense_three_sum_" + type)
                    return;
                if (tree && target == "hp_dense_three_tree_" + type)
                    return;
                reject(name, "inconsistent three-input ABI");
            }
            if (k.algorithm == Algorithm::map &&
                (target == "hp_dense_map_" + type || target == "hp_reuse_map_" + type ||
                 (!k.monad && !k.broadcast &&
                  (target == "hp_reuse_left_map_" + type || target == "hp_reuse_both_map_" + type))))
                return;
            if (k.algorithm == Algorithm::checked_sum && target == "hp_dense_checked_sum_i32")
                return;
            if (k.algorithm == Algorithm::checked_scan && target == "hp_dense_checked_scan_i32")
                return;
            if (k.algorithm == Algorithm::matches) {
                if (k.combine == Combine::single && target == "hp_bitmap_build_" + type)
                    return;
                if (k.combine != Combine::single && target == "hp_bounds_indices_" + type)
                    return;
                if (k.combine == Combine::single &&
                    (target == "hp_indices_" + type || target == "hp_slice_indices_" + type ||
                     target == "hp_pick_filter_" + type))
                    return;
                if (k.combine == Combine::single && target == "hp_pick_sum_" + type &&
                    ins.args[3].text.find('\0') != std::string::npos)
                    return;
                reject(name, "invalid match consumer");
            }
            if (k.combine != Combine::single) {
                if (ins.args[4].kind != Arg::Kind::value)
                    reject(name, "missing second threshold");
                if (k.algorithm == Algorithm::filter &&
                    (target == "hp_bounds_filter_" + type || target == "hp_bounds_reuse_" + type ||
                     target == "hp_bounds_sum_" + type ||
                     (k.type != Element::i32 && target == "hp_bounds_tree_" + type)))
                    return;
                if (k.algorithm == Algorithm::count &&
                    (target == "hp_bounds_count_" + type || target == "hp_bounds_any_" + type ||
                     target == "hp_bounds_all_" + type || target == "hp_bounds_odd_" + type))
                    return;
                reject(name, "invalid paired comparison");
            }
            if (k.algorithm == Algorithm::count &&
                (target == "hp_mask_any_" + type || target == "hp_mask_all_" + type ||
                 target == "hp_mask_odd_" + type))
                return;
            if (k.algorithm == Algorithm::filter &&
                (target == "hp_dense_filter_" + type || target == "hp_reuse_filter_" + type ||
                 target == "hp_slice_filter_" + type || target == "hp_selected_sum_" + type ||
                 (k.type != Element::i32 && target == "hp_selected_tree_" + type)))
                return;
            if (k.algorithm == Algorithm::count &&
                (target == "hp_dense_count_" + type || target == "hp_pick_count_" + type))
                return;
            if (sum && target == "hp_dense_sum_" + type)
                return;
            if (tree && target == "hp_dense_tree_" + type)
                return;
            if (k.extreme() && target == "hp_dense_extreme_" + type)
                return;
            if (k.algorithm == Algorithm::row_sum && target == "hp_dense_axis_rows_" + type)
                return;
            if (k.algorithm == Algorithm::weighted_rows && target == "hp_dense_axis_weighted_" + type)
                return;
            if (k.algorithm == Algorithm::axis_sum && target == "hp_dense_axis_sum_" + type)
                return;
            if (k.algorithm == Algorithm::axis_scan && target == "hp_dense_axis_scan_" + type)
                return;
            if (k.algorithm == Algorithm::matrix &&
                (target == "hp_dense_matrix_" + type || target == "hp_dense_cross_" + type))
                return;
            if (k.algorithm == Algorithm::matrix &&
                (target == "hp_dense_gram_" + type || target == "hp_dense_column_gram_" + type) &&
                ins.args[0].kind == Arg::Kind::value && ins.args[1].kind == Arg::Kind::value &&
                ins.args[0].id() == ins.args[1].id())
                return;
        }
        reject(name, "incompatible kernel reference from " + target);
    }
    size_t function(const Function& fn, const DebugInfo& debug, std::vector<bool>& seen) const {
        if (fn.values < 3 || fn.code.empty() || fn.code.back().action != Action::finish)
            reject(fn.symbol, "missing result");
        size_t tests = 0;
        std::vector<uint8_t> state(size_t(fn.values) + 1);
        std::vector<uint8_t> plans(state.size()), bitmaps(state.size());
        std::vector<Ordering> permutations(state.size());
        std::vector<Repeated> repeats(state.size());
        std::vector<Id> limited(state.size());
        Handles handles(state.size());
        std::vector<bool> self(state.size());
        const auto stable = stable_records(fn);
        Id restart = 0;
        state[1] = state[2] = state[3] = 1;
        std::vector<bool> transient(state.size());
        std::set<std::string> labels;
        // A guarded arm ends in a return. Values made inside it cannot
        // dominate the destination of the forward jump around that arm.
        struct Guard {
            std::string label;
            std::vector<Id> locals;
        };
        std::vector<Guard> guards;
        const Checkpoint* first_point = nullptr;
        for (const auto& op : fn.code) {
            if (op.target == "hp_debug_point") {
                const auto index = op.args[5].bits - 1;
                if (!debug.matches(fn, op, index, first_point) || seen[index])
                    reject(fn.symbol, "invalid source checkpoint");
                seen[index] = true;
                if (!first_point)
                    first_point = &debug.points[index];
            }
            for (size_t i = 0; i < op.args.size(); ++i) {
                const auto& a = op.args[i];
                if (a.kind == Arg::Kind::value && (a.bits > fn.values || state[a.id()] != 1))
                    reject(fn.symbol, "value has no dominating definition");
                if (a.kind == Arg::Kind::value && transient[a.id()] &&
                    (op.action != Action::exit_if || op.args[0].id() != a.id() || op.args[1].id() != a.id()))
                    reject(fn.symbol, "optional projection may only return immediately");
                if (a.kind == Arg::Kind::value && limited[a.id()] && op.target != "hp_retire" &&
                    !(i == 1 &&
                      (op.target == "hp_take" || op.target == "hp_consume_take" ||
                       op.target == "hp_borrow_take") &&
                      op.args[0].kind == Arg::Kind::value && op.args[0].id() == limited[a.id()]))
                    reject(fn.symbol, "bounded rows escaped the matching take");
                if (a.kind == Arg::Kind::address)
                    reference(op, i);
            }
            if (restart && (op.action != Action::finish || op.args[0].kind != Arg::Kind::value ||
                            op.args[0].id() != restart))
                reject(fn.symbol, "tail call must return immediately");
            restart = 0;
            if (op.target == "hp_cell_vector") {
                if (op.action != Action::call || !op.result || op.result > fn.values ||
                    op.args[0].kind != Arg::Kind::value || op.args[0].id() != 2 ||
                    op.args[1].kind != Arg::Kind::value || op.args[1].id() != 3 ||
                    op.args[2].kind != Arg::Kind::value || !self[op.args[2].id()] ||
                    op.args[3].kind != Arg::Kind::string || op.args[3].text.find('\0') != std::string::npos ||
                    fn.code.data() + fn.code.size() - &op < 3 || (&op)[1].action != Action::exit_if ||
                    (&op)[1].args[0].id() != op.result || (&op)[1].args[1].id() != op.result)
                    reject(fn.symbol, "invalid cell vector or missing fallback");
                transient[op.result] = true;
            }
            if (op.target == "hp_ordered_lookup") {
                const auto& names = op.args[3].text;
                if (op.action != Action::call || !op.result || op.result > fn.values ||
                    op.args[0].kind != Arg::Kind::value || op.args[1].kind != Arg::Kind::value ||
                    op.args[2].kind != Arg::Kind::immediate || op.args[2].bits > 1 ||
                    op.args[3].kind != Arg::Kind::string || names.empty() || !names.front() ||
                    !names.back() || std::count(names.begin(), names.end(), '\0') != 3 ||
                    names.find(std::string(2, '\0')) != names.npos ||
                    fn.code.data() + fn.code.size() - &op < 3 || (&op)[1].action != Action::exit_if ||
                    (&op)[1].args[0].id() != op.result || (&op)[1].args[1].id() != op.result)
                    reject(fn.symbol, "invalid ordered lookup or missing fallback");
                transient[op.result] = true;
            }
            if (op.target == "hp_index_value") {
                const auto& path = op.args[3].text;
                if (op.action != Action::call || !op.result || op.result > fn.values ||
                    op.args[0].kind != Arg::Kind::value || op.args[1].kind != Arg::Kind::value ||
                    op.args[2].kind != Arg::Kind::value || op.args[3].kind != Arg::Kind::string ||
                    path.size() < 2 || (path.front() != 'b' && path.front() != 's') ||
                    std::count(path.begin(), path.end(), '.') != 1 || path.find('\0') != path.npos ||
                    fn.code.data() + fn.code.size() - &op < 3 || (&op)[1].action != Action::exit_if ||
                    (&op)[1].args[0].id() != op.result || (&op)[1].args[1].id() != op.result)
                    reject(fn.symbol, "invalid indexed projection or missing fallback");
                transient[op.result] = true;
            }
            const auto compressed = run_value(op, plans);
            const auto bitmap = bitmap_value(op, bitmaps);
            const auto ordered = permutation_value(op, permutations);
            const auto repeated = repeat_value(op, repeats);
            if (op.action == Action::call)
                boundary(op);
            const auto extra = op.args[4].kind;
            if (!projection_call(op.target) && op.target != "hp_advance_i32" &&
                op.target != "hp_convert_column" && op.target != "hp_decode_digits" &&
                op.target != "hp_record_reduce" && op.target != "hp_step_reduce" &&
                !segment_fold_call(op.target) && !expansion_call(op.target) && !sparse_expansion(op.target) &&
                op.target != "hp_edit_cycle" && op.target != "hp_edit_member" && op.target != "hp_cycle" &&
                op.target != "hp_indexed_cycle" && op.target != "hp_fields_4" &&
                !filtered_segment(op.target) && !byte_query_call(op.target) && op.target != "hp_ascii_rank" &&
                op.target != "hp_system_now" && op.target != "hp_system_widen" &&
                op.target != "hp_system_project" && op.target != "hp_join_byte_text" &&
                op.target != "hp_debug_point" && !op.target.starts_with("hp_try_") &&
                op.args[5].kind != Arg::Kind::null)
                reject(fn.symbol, "unexpected sixth argument");
            if (op.target == "hp_seal" || op.target == "hp_seal_box" || op.target == "hp_seal_open") {
                using K = Arg::Kind;
                const bool declare = op.target == "hp_seal";
                if (op.action != Action::call || (declare && fn.symbol != "hapanta_entry") ||
                    op.args[0].kind != (declare ? K::null : K::value) || op.args[1].kind != K::value ||
                    op.args[2].kind != (declare ? K::string : K::null) ||
                    (declare && op.args[2].text.empty()) || op.args[3].kind != K::string || extra != K::null)
                    reject(fn.symbol, "invalid seal operation");
            } else if (filtered_segment(op.target)) {
                using K = Arg::Kind;
                const auto& sites = op.args[3].text;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::value || op.args[3].kind != K::string || extra != K::address ||
                    op.args[5].kind != K::address || sites.size() < 7 ||
                    std::count(sites.begin() + 4, sites.end(), '\0') != 3)
                    reject(fn.symbol, "invalid filtered segment consumer");
            } else if (segment_call(op.target)) {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::value || op.args[3].kind != K::string || extra != K::string)
                    reject(fn.symbol, "invalid segment consumer");
            } else if (op.target == "hp_edit_cycle" || op.target == "hp_edit_member" ||
                       op.target == "hp_cycle" || op.target == "hp_indexed_cycle") {
                using K = Arg::Kind;
                const bool capture = op.target == "hp_edit_member";
                const bool editing = capture || op.target == "hp_edit_cycle";
                const bool replay =
                    op.target == "hp_indexed_cycle" && fn.code.size() > 2 && &op == &fn.code[2] &&
                    (fn.code[0].target == "hp_edit_cycle" || fn.code[0].target == "hp_edit_member");
                if (editing &&
                    (fn.code.size() < 4 || fn.code[1].action != Action::exit_if ||
                     fn.code[1].args[0].id() != op.result || fn.code[1].args[1].id() != op.result ||
                     fn.code[2].target != "hp_indexed_cycle"))
                    reject(fn.symbol, "missing indexed edit fallback");
                if (fn.visible || (!replay && &op != &fn.code.front()) || op.action != Action::call ||
                    op.args[0].kind != K::value || op.args[0].id() != 1 || op.args[1].kind != K::value ||
                    op.args[1].id() != 2 || op.args[2].kind != K::value || op.args[2].id() != 3 ||
                    op.args[3].kind != K::string || extra != (capture ? K::string : K::address) ||
                    (capture && op.args[4].text.empty()) || op.args[5].kind != K::address ||
                    (!editing && op.args[4].text != fn.symbol + "$cycle") || op.args[5].text != fn.symbol)
                    reject(fn.symbol, "invalid counted iteration");
            } else if (op.target == "hp_block_text") {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value ||
                    op.args[1].kind != K::address || op.args[2].kind != K::string ||
                    op.args[3].kind != K::string || extra != K::immediate)
                    reject(fn.symbol, "invalid block encoder");
            } else if (op.target == "hp_column_map") {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value ||
                    op.args[1].kind != K::address || op.args[2].kind != K::string ||
                    op.args[3].kind != K::string || extra != K::immediate ||
                    op.args[4].bits != op.args[2].text.size())
                    reject(fn.symbol, "invalid column map descriptor");
            } else if (op.target.starts_with("hp_try_")) {
                using K = Arg::Kind;
                if (op.action != Action::call || !op.result || op.result > fn.values ||
                    op.args[1].kind != K::value || op.args[2].kind != K::address ||
                    op.args[3].kind != K::string || extra != K::immediate ||
                    fn.code.data() + fn.code.size() - &op < 3 || (&op)[1].action != Action::exit_if ||
                    (&op)[1].args[0].id() != op.result || (&op)[1].args[1].id() != op.result)
                    reject(fn.symbol, "invalid native specialization or missing replay");
                transient[op.result] = true;
            } else if (op.target == "hp_text_join" || op.target == "hp_each_text" ||
                       op.target == "hp_join_byte_text" || op.target == "hp_join_shown") {
                using K = Arg::Kind;
                const bool table = op.target == "hp_each_text";
                const bool fused = op.target == "hp_join_byte_text" || op.target == "hp_join_shown";
                const auto& sites = op.args[3].text;
                if (op.action != Action::call || op.args[0].kind != (table ? K::null : K::value) ||
                    op.args[1].kind != K::value || op.args[2].kind != K::value ||
                    op.args[3].kind != K::string || sites.empty() || !sites.front() || !sites.back() ||
                    std::count(sites.begin(), sites.end(), '\0') != int(fused) ||
                    extra != (table   ? K::string
                              : fused ? K::value
                                      : K::null) ||
                    (table && !TextMap::valid(op.args[4].text)) ||
                    (op.target == "hp_join_byte_text" &&
                     (op.args[5].kind != K::string || !TextMap::valid(op.args[5].text))))
                    reject(fn.symbol, "invalid text map arguments");
            } else if (op.target == "hp_widen_tag") {
                using K = Arg::Kind;
                const auto& fields = op.args[2].text;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::string || op.args[3].kind != K::string || extra != K::null ||
                    fields.empty() || !fields.front() || !fields.back() ||
                    std::count(fields.begin(), fields.end(), '\0') != 1)
                    reject(fn.symbol, "invalid tag projection");
            } else if (op.target == "hp_system" || op.target == "hp_system_now" ||
                       op.target == "hp_system_widen" || op.target == "hp_system_project") {
                using K = Arg::Kind;
                const auto* api = host::get(op.args[4].bits);
                if (op.action != Action::call || !api || extra != K::immediate ||
                    op.args[0].kind != (api->dyad() ? K::value : K::null) || op.args[1].kind != K::value ||
                    op.args[2].kind != K::address || op.args[3].kind != K::string ||
                    op.args[5].kind != (op.target == "hp_system_now" ? K::string
                                        : (op.target == "hp_system_widen" || op.target == "hp_system_project")
                                            ? K::value
                                            : K::null))
                    reject(fn.symbol, "invalid system import arguments");
                if (op.target == "hp_system_widen" || op.target == "hp_system_project") {
                    if (op.target == "hp_system_project" && (fn.visible || !op.result))
                        reject(fn.symbol, "invalid projected system return");
                    const auto& sites = op.args[3].text;
                    if ((api->abi != host::Abi::query_i64 && api->abi != host::Abi::store_u64) ||
                        sites.empty() || !sites.front() || !sites.back() ||
                        sites.find(std::string_view("\0\0", 2)) != std::string::npos ||
                        std::count(sites.begin(), sites.end(), '\0') != 3)
                        reject(fn.symbol, "invalid widened system result");
                }
            } else if (projection_call(op.target)) {
                using K = Arg::Kind;
                const bool triple = op.target.starts_with("hp_dense_project_three_") ||
                                    op.target.starts_with("hp_reuse_project_three_");
                const auto& alternative = op.args[triple ? 5 : 4];
                if (op.action != Action::call || (triple ? extra != K::value : op.args[5].kind != K::null) ||
                    (alternative.kind != K::address &&
                     !(alternative.kind == K::immediate && !alternative.bits)))
                    reject(fn.symbol, "invalid projection kernel arguments");
            } else if (op.target.starts_with("hp_fields_")) {
                using K = Arg::Kind;
                const auto n = field_count(op.target);
                if (!n || op.action != Action::call || op.args[0].kind != K::value ||
                    op.args[1].kind != (n >= 2 ? K::value : K::null) || op.args[2].kind != K::string ||
                    op.args[3].kind != K::string || extra != (n >= 3 ? K::value : K::null) ||
                    op.args[5].kind != (n >= 4 ? K::value : K::null))
                    reject(fn.symbol, "invalid small record arguments");
                auto names = std::string_view(op.args[2].text);
                std::string_view before;
                for (unsigned j = 0; j < n; ++j) {
                    auto end = names.find('\0');
                    auto name = names.substr(0, end);
                    if (name <= before || (end == names.npos) != (j + 1 == n))
                        reject(fn.symbol, "invalid small record layout");
                    before = name;
                    if (end != names.npos)
                        names.remove_prefix(end + 1);
                }
            } else if (op.target == "hp_read_tag" || op.target == "hp_read_field") {
                if (op.target == "hp_read_tag" &&
                    (fn.code.data() + fn.code.size() - &op < 3 || (&op)[1].action != Action::exit_unless ||
                     (&op)[1].args[0].id() != op.result || (&op)[1].args[1].id() != op.args[0].id()))
                    reject(fn.symbol, "unguarded optional field");
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || !stable[op.args[0].id()] ||
                    op.args[1].kind != K::null || op.args[2].kind != K::string || op.args[2].text.empty() ||
                    op.args[3].kind != K::string || extra != K::null || op.args[5].kind != K::null)
                    reject(fn.symbol, "invalid borrowed record field");
            } else if (op.target == "hp_shared_value") {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::string || op.args[3].kind != K::string || extra != K::string ||
                    op.args[5].kind != K::null)
                    reject(fn.symbol, "invalid cell value read");
            } else if (op.target == "hp_call_now") {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value ||
                    (op.args[1].kind != K::null && op.args[1].kind != K::value) ||
                    op.args[2].kind != K::value || op.args[3].kind != K::string || extra != K::string ||
                    op.args[5].kind != K::null)
                    reject(fn.symbol, "invalid immediate request");
            } else if (op.target == "hp_recur") {
                using K = Arg::Kind;
                if (op.action != Action::call || fn.visible || op.args[0].kind != K::value ||
                    !self[op.args[0].id()] || (op.args[1].kind != K::null && op.args[1].kind != K::value) ||
                    op.args[2].kind != K::value || op.args[3].kind != K::string ||
                    (extra != K::string && !(extra == K::immediate && !op.args[4].bits)))
                    reject(fn.symbol, "invalid tail call");
                restart = op.result;
            } else if (byte_query_call(op.target)) {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::address || op.args[3].kind != K::string || extra != K::immediate ||
                    op.args[5].kind != (op.target == "hp_byte_query" ? K::string : K::value))
                    reject(fn.symbol, "invalid byte query arguments");
                if (op.target != "hp_byte_query") {
                    const auto& sites = op.args[3].text;
                    if (sites.empty() || !sites.front() || !sites.back() ||
                        sites.find(std::string(2, '\0')) != sites.npos ||
                        std::count(sites.begin(), sites.end(), '\0') !=
                            (op.target == "hp_byte_select_text" ? 2 : 1))
                        reject(fn.symbol, "invalid positional query source locations");
                }
            } else if (expansion_call(op.target) || sparse_expansion(op.target)) {
                using K = Arg::Kind;
                const auto& sites = op.args[3].text;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::value || op.args[3].kind != K::string || extra != K::address ||
                    op.args[5].kind != K::immediate || sites.empty() || !sites.front() || !sites.back() ||
                    sites.find(std::string(2, '\0')) != sites.npos ||
                    std::count(sites.begin(), sites.end(), '\0') != (op.target.ends_with("_text")     ? 5
                                                                     : op.target.ends_with("_decode") ? 3
                                                                                                      : 1) ||
                    (op.target.ends_with("_text") && !ResultTags(sites).valid()))
                    reject(fn.symbol, "invalid expansion arguments");
            } else if (op.target == "hp_join_fold" || op.target == "hp_join_tree") {
                using K = Arg::Kind;
                const auto& plan = op.args[4].text;
                if (op.action != Action::call || op.args[1].kind != K::value || op.args[2].kind != K::value ||
                    (op.args[0].kind != K::null &&
                     (op.target == "hp_join_tree" || op.args[0].kind != K::value)) ||
                    op.args[3].kind != K::string || extra != K::string || plan.find('\0') != plan.npos ||
                    (plan != "boxed" && plan != "plain" && !plan.starts_with("text:") &&
                     !plan.starts_with("bytes:") && !(plan.starts_with("field:") && plan.size() > 6)))
                    reject(fn.symbol, "invalid join reduction");
            } else if (op.target == "hp_record_reduce" || op.target == "hp_step_reduce" ||
                       segment_fold_call(op.target)) {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::value || op.args[3].kind != K::string || extra != K::address ||
                    op.args[5].kind != (op.target == "hp_record_reduce" || op.target == "hp_segment_record"
                                            ? K::string
                                            : K::immediate))
                    reject(fn.symbol, "invalid recurrence arguments");
                if (op.target == "hp_segment_fold") {
                    const auto& plan = op.args[3].text;
                    const auto shape = RecurrenceShape::read(static_cast<unsigned>(op.args[5].bits));
                    if (plan.size() < 11 || !plan[8] || !plan.back() ||
                        std::count(plan.begin() + 8, plan.end(), '\0') != 1 ||
                        (shape.state == Scalar::flag && static_cast<unsigned char>(plan[0]) > 1))
                        reject(fn.symbol, "invalid segment fold seed or source locations");
                }
            } else if (op.target == "hp_decode_digits") {
                using K = Arg::Kind;
                const auto adjusted = op.args[1].kind == K::value;
                if (op.action != Action::call || op.args[0].kind != K::value ||
                    (!adjusted && op.args[1].kind != K::null) || op.args[2].kind != K::immediate ||
                    op.args[2].bits < 2 || op.args[2].bits > 256 || op.args[3].kind != K::string ||
                    (extra != K::string && !(adjusted && extra == K::immediate && !op.args[4].bits)) ||
                    op.args[5].kind != (adjusted ? K::string : K::immediate) ||
                    (!adjusted && op.args[5].bits))
                    reject(fn.symbol, "invalid packed radix reduction");
            } else if (op.target == "hp_convert_column") {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::string || op.args[2].text.empty() ||
                    op.args[2].text.find('\0') != std::string::npos || op.args[3].kind != K::string ||
                    extra != K::value || op.args[5].kind != K::string)
                    reject(fn.symbol, "invalid numeric column projection");
            } else if (op.target == "hp_digit_count" || op.target == "hp_floor_ratio" ||
                       op.target == "hp_ceil_ratio") {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::string || op.args[3].kind != K::string || extra != K::null)
                    reject(fn.symbol, "invalid numeric projection");
            } else if (op.target == "hp_byte_rank" || op.target == "hp_ascii_rank") {
                using K = Arg::Kind;
                if (op.action != Action::call || op.args[0].kind != K::value || op.args[1].kind != K::value ||
                    op.args[2].kind != K::address || op.args[3].kind != K::string || extra != K::immediate)
                    reject(fn.symbol, "invalid byte map arguments");
                if (op.target == "hp_ascii_rank") {
                    const auto suffix = op.args[5].kind;
                    const auto& table = op.args[3].text;
                    if ((suffix != K::value && (suffix != K::immediate || op.args[5].bits)) ||
                        table.empty() || !table.front() || !table.back() ||
                        table.find(std::string(2, '\0')) != std::string::npos ||
                        std::count(table.begin(), table.end(), '\0') != (suffix == K::value ? 5 : 4) ||
                        !ResultTags(table).valid())
                        reject(fn.symbol, "invalid text locations or suffix");
                }
            } else if (op.target == "hp_advance_i32" || op.target == "hp_advance_integer") {
                if (extra != Arg::Kind::immediate)
                    reject(fn.symbol, "missing step coefficient");
            } else if (op.target == "hp_slot") {
                if (extra != Arg::Kind::immediate)
                    reject(fn.symbol, "missing closure slot");
            } else if (op.target.starts_with("hp_rule_")) {
                using K = Arg::Kind;
                const auto pattern = std::string_view(op.target).substr(8);
                const bool literal = pattern == "literal";
                if ((!literal && (pattern.empty() || pattern.size() > 2 ||
                                  pattern.find_first_not_of("pc") != pattern.npos)) ||
                    op.args[0].kind != K::address ||
                    (op.args[1].kind != K::value && op.args[1].kind != K::null) ||
                    op.args[2].kind != K::value || op.args[3].kind != K::string ||
                    extra != (pattern.size() == 2 ? K::value : K::null))
                    reject(fn.symbol, "invalid rule patterns");
            } else if (op.target.starts_with("hp_rank_at_")) {
                using K = Arg::Kind;
                if (extra != K::address || op.args[2].kind != K::address || op.args[3].kind != K::string ||
                    op.args[0].kind != K::value || op.args[1].kind != K::value)
                    reject(fn.symbol, "invalid rank query");
                const auto before = kernels.at(op.args[2].text)->predicate;
                const auto after = kernels.at(op.args[4].text)->predicate;
                if (!(before == Predicate::le && after == Predicate::lt) &&
                    !(before == Predicate::ge && after == Predicate::gt))
                    reject(fn.symbol, "invalid rank tie order");
            } else if (op.target.starts_with("hp_chain_")) {
                const auto kind =
                    op.target.starts_with("hp_chain_map_") ? Arg::Kind::null : Arg::Kind::address;
                if (extra != kind || op.args[2].kind != Arg::Kind::address ||
                    op.args[3].kind != Arg::Kind::string)
                    reject(fn.symbol, "invalid checked chain");
            } else if (op.target == "hp_reverse_contract") {
                if (extra != Arg::Kind::null || op.args[0].kind != Arg::Kind::value ||
                    op.args[1].kind != Arg::Kind::value || op.args[2].kind != Arg::Kind::null ||
                    op.args[3].kind != Arg::Kind::string)
                    reject(fn.symbol, "invalid reversed dot");
            } else if (op.target == "hp_integer_products" || op.target == "hp_reverse_products" ||
                       op.target == "hp_quotient_total") {
                if (extra != Arg::Kind::string || op.args[0].kind != Arg::Kind::value ||
                    op.args[1].kind != Arg::Kind::value || op.args[2].kind != Arg::Kind::string ||
                    op.args[3].kind != Arg::Kind::string)
                    reject(fn.symbol, "invalid fused exact reduction");
            } else if (op.target.starts_with("hp_dense_axis_")) {
                if (extra != Arg::Kind::string || op.args[2].kind != Arg::Kind::address)
                    reject(fn.symbol, "missing axis descriptor");
            } else if (op.target.starts_with("hp_slice_") || op.target.starts_with("hp_pick_")) {
                if (extra != Arg::Kind::value || op.args[2].kind != Arg::Kind::address ||
                    op.args[0].kind != Arg::Kind::value || op.args[1].kind != Arg::Kind::value)
                    reject(fn.symbol, "invalid bounded filter");
            } else if (op.target.starts_with("hp_bounds_")) {
                if (extra != Arg::Kind::value || op.args[2].kind != Arg::Kind::address)
                    reject(fn.symbol, "invalid paired comparison");
            } else if (op.target.starts_with("hp_dense_three_") || op.target.starts_with("hp_reuse_three_")) {
                if (extra != Arg::Kind::value || op.args[2].kind != Arg::Kind::address)
                    reject(fn.symbol, "invalid three-input operation");
            } else if (op.target == "hp_sample_gather" || op.target == "hp_sample_take_rows") {
                if (extra != Arg::Kind::value)
                    reject(fn.symbol, "missing logical gather length");
            } else if (op.target == "hp_perm_take" || op.target == "hp_take_rows") {
                if (extra != Arg::Kind::value)
                    reject(fn.symbol, "missing gather take count");
            } else if (op.target == "hp_partial_order_up" || op.target == "hp_partial_order_down") {
                if (extra != Arg::Kind::value || op.args[0].kind != Arg::Kind::value ||
                    op.args[1].kind != Arg::Kind::value || op.args[2].kind != Arg::Kind::string ||
                    op.args[3].kind != Arg::Kind::string)
                    reject(fn.symbol, "invalid partial grade");
            } else if (extra != Arg::Kind::null && op.target != "hp_debug_point")
                reject(fn.symbol, "unexpected stack argument");
            if (op.action == Action::call) {
                if (!op.target.starts_with("hp_") || !op.result || op.result > fn.values || state[op.result])
                    reject(fn.symbol, "invalid call or duplicate definition");
                state[op.result] = 1;
                self[op.result] = op.target == "hp_self";
                plans[op.result] = compressed;
                bitmaps[op.result] = bitmap;
                permutations[op.result] = ordered;
                repeats[op.result] = repeated;
                if (op.target == "hp_perm_take" || op.target == "hp_take_rows")
                    limited[op.result] = op.args[4].id();
                if (op.target == "hp_sample_take_rows")
                    limited[op.result] = op.args[2].id();
                if (op.target == "hp_retire" && op.args[0].kind == Arg::Kind::value)
                    limited[op.result] = limited[op.args[0].id()];
                if (!guards.empty())
                    guards.back().locals.push_back(op.result);
                if (op.target == "hp_test")
                    ++tests;
            } else if (op.result)
                reject(fn.symbol, "unexpected result definition");
            handles.check(op, fn.symbol);
            if (op.action == Action::jump_if || op.action == Action::jump_unless) {
                if (op.target.empty() || !labels.insert(op.target).second)
                    reject(fn.symbol, "duplicate jump target");
                guards.push_back({op.target, {}});
            }
            if (op.action == Action::label) {
                if (guards.empty() || guards.back().label != op.target)
                    reject(fn.symbol, "unmatched guard");
                for (auto id : guards.back().locals)
                    state[id] = 2;
                guards.pop_back();
            }
        }
        if (restart)
            reject(fn.symbol, "missing return after tail call");
        if (!guards.empty())
            reject(fn.symbol, "missing jump target");
        return tests;
    }
};
} // namespace

void verify(const Program& p) {
    Symbols symbols;
    for (const auto& k : p.kernels) {
        if (k.symbol.empty() || host::reserved(k.symbol) || !symbols.kernels.emplace(k.symbol, &k).second)
            reject(k.symbol, "duplicate kernel");
        kernel(k);
    }
    for (const auto& k : p.byte_maps) {
        if (!k.valid() || k.symbol.empty() || host::reserved(k.symbol) ||
            symbols.kernels.contains(k.symbol) || !symbols.bytes.emplace(k.symbol, &k).second)
            reject(k.symbol, "invalid byte map");
    }
    for (const auto& k : p.recurrences) {
        if (!k.valid() || k.symbol.empty() || host::reserved(k.symbol) ||
            symbols.kernels.contains(k.symbol) || symbols.bytes.contains(k.symbol) ||
            !symbols.loops.emplace(k.symbol, &k).second)
            reject(k.symbol, "invalid recurrence");
    }
    for (const auto& fn : p.functions) {
        if (fn.symbol.empty() || host::reserved(fn.symbol) || symbols.kernels.contains(fn.symbol) ||
            symbols.bytes.contains(fn.symbol) || symbols.loops.contains(fn.symbol) ||
            !symbols.functions.insert(fn.symbol).second)
            reject(fn.symbol, "duplicate function");
    }
    for (const auto& s : p.specializations)
        if (!s || s->symbol.empty() || !s->valid() || host::reserved(s->symbol) ||
            symbols.kernels.contains(s->symbol) || symbols.bytes.contains(s->symbol) ||
            symbols.loops.contains(s->symbol) || symbols.functions.contains(s->symbol) ||
            !symbols.specializations.emplace(s->symbol, s.get()).second)
            reject("specialization", "invalid or duplicate native specialization");
    for (const auto& k : p.devices)
        if (!gpu::valid(k.variants) || k.symbol.empty() || host::reserved(k.symbol) ||
            symbols.kernels.contains(k.symbol) || symbols.bytes.contains(k.symbol) ||
            symbols.loops.contains(k.symbol) || symbols.functions.contains(k.symbol) ||
            symbols.specializations.contains(k.symbol) || !symbols.devices.insert(k.symbol).second)
            reject(k.symbol, "invalid or duplicate GPU map");
    size_t count = 0;
    std::vector<bool> seen(p.debug.points.size());
    for (const auto& fn : p.functions)
        count += symbols.function(fn, p.debug, seen);
    if (std::ranges::find(seen, false) != seen.end())
        reject("debug", "missing source checkpoint");
    if (count != p.tests)
        reject("entry", "test count differs from scheduled calls");
    verify_captures(p);
}
} // namespace hap::ir
