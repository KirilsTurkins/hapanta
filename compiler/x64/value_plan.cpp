#include "x64/value_plan.hpp"
#include "x64/value_literals.hpp"
#include "common/standard.hpp"
#include "common/byte_pair.hpp"

#include <algorithm>
#include <charconv>
#include <set>

namespace hap::x64::value_code {
using namespace ir;
using namespace rt::transient;
using K = Arg::Kind;
using A = Action;

Word immediate_literal(const Instruction& op) {
    auto& args = op.args;
    if (op.target == "hp_any")
        return wildcard;
    if (op.target == "hp_unit")
        return nothing;
    if (op.target == "hp_flag")
        return truth_word(args[0].bits != 0);
    if (op.target == "hp_number") {
        if (args[2].text == "u32" && args[0].bits <= UINT32_MAX)
            return index_word(static_cast<uint32_t>(args[0].bits));
        if (args[2].text == "u64")
            return wide_word(args[0].bits);
        if (args[2].text == "i64")
            return fixed_word(std::bit_cast<int64_t>(args[0].bits));
        if (args[2].text == "u8" && args[0].bits < 256)
            return byte_word(static_cast<uint8_t>(args[0].bits));
        if (args[2].text == "ℤ") {
            const auto& text = args[1].text;
            auto last = text.data() + text.size();
            int64_t n;
            auto [end, error] = std::from_chars(text.data(), last, n);
            if (error == std::errc{} && end == last)
                return number_word(n);
        }
    }
    if (op.target == "hp_form") {
        const auto& name = args[0].text;
        if (name == "·")
            return form_word(rt::Kind::any);
        if (name == "text")
            return form_word(rt::Kind::text);
        if (name == "ℤ")
            return form_word(rt::Kind::integer);
        if (name == "flag")
            return form_word(rt::Kind::flag);
        if (name == "u8")
            return form_word(rt::Kind::u8);
        if (name == "unit")
            return form_word(rt::Kind::unit);
        if (name == "f32")
            return form_word(rt::Kind::f32);
        if (name == "f64")
            return form_word(rt::Kind::f64);
        if (name == "u32")
            return form_word(rt::Kind::u32);
        if (name == "u64")
            return form_word(rt::Kind::u64);
        if (name == "i64")
            return form_word(rt::Kind::i64);
        if (name == "i32")
            return form_word(rt::Kind::i32);
    }
    return 0;
}
namespace {
bool pure_verb(std::string_view target) {
    if (!target.starts_with("hp_std_"))
        return false;
    static const auto members = [] {
        std::set<std::string_view> names;
        for (auto& [_, member] : standard::catalog())
            if (!member.request() && !member.data() && member.access == "pure")
                names.insert(member.target);
        return names;
    }();
    return members.contains(target.substr(3));
}

// A helper returns one equivalent word or declines. Zero is never a
// user result. Effectful calls require the separate continuation pass.
Step lower(const Instruction& op, const Entries& entries) {
    if (op.action != A::call)
        return Step(Step::Mode::branch, op);
    auto& t = op.target;
    if (auto bits = immediate_literal(op))
        return Step(bits);
    if (t == "hp_self")
        return Step(Step::Mode::self, op);
    if (t == "hp_capture" && op.args[1].kind == K::immediate) {
        // The upper dword is the verified environment width. Only the
        // lower dword is the one-based capture ordinal.
        auto offset = (uint32_t(op.args[1].bits) - 1) * sizeof(Word);
        if (offset > INT32_MAX)
            return Step{};
        auto step = Step(Step::Mode::capture, op);
        step.literal = offset;
        return step;
    }
    if (t == "hp_retire" || t == "hp_left" || t == "hp_right") {
        auto step = Step(Step::Mode::alias, op);
        if (t == "hp_right")
            step.args[0] = op.args[1];
        return step;
    }
    if (t == "hp_text" && (op.args[1].bits == 2 || !op.args[1].bits) &&
        op.args[0].text.find('\0') == std::string::npos) {
        auto step = Step("literal", op);
        step.args[1] = Arg::imm(op.args[0].text.size());
        step.args[2] = Arg::imm(op.args[1].bits == 2);
        return step;
    }
    if (t == "hp_array_literal")
        return sequence(op);
    if (t == "hp_decode_digits") {
        // Only ordinary replay uses the three diagnostic locations.
        auto step = Step("decode_digits", op);
        step.args[3] = step.args[4] = step.args[5] = {};
        return step;
    }
    if (t == "hp_reinterpret") {
        auto step = Step("roundtrip", op);
        step.args[2] = {};
        return step;
    }
    if (t == "hp_decode_swap" || t == "hp_pack_swap") {
        auto step = Step(t == "hp_pack_swap" ? "pack_bytes" : "decode", op);
        step.args[2] = Arg{};
        return step;
    }
    // A closure built inside a compiled equation retains only words
    // owned by this invocation. Its body must already have an entry.
    if (t == "hp_rule_p" || t == "hp_rule_pp" || (t == "hp_function" && op.args[2].kind == K::null)) {
        auto body = entries.find(op.args[0].text);
        if (body == entries.end() || op.args[0].kind != K::address)
            return Step{};
        auto step = Step(t == "hp_rule_pp" ? "rule_pp" : "rule_p", op);
        step.args[0] = Arg::addr(body->second);
        if (t == "hp_function")
            step.args[2] = Arg::imm(wildcard);
        return step;
    }
    if (t == "hp_seal_open")
        return Step("seal_open", op);
    // These operations allocate a fresh result and may need a durable
    // representation of any of the three inputs. Keep the original site.
    if (t == "hp_seal_box" || t == "hp_update_at" || t == "hp_first_duplicate" || t == "hp_stateful") {
        auto step = Step("owned", op);
        step.args[4] = Arg::addr(t);
        step.args[5] = op.args[3].kind == K::string ? op.args[3] : Arg::imm(0);
        return step;
    }
    if (t == "hp_box_field" || t == "hp_index_rule" || t == "hp_join" || t == "hp_consume_join" ||
        t == "hp_tail_join") {
        auto step = Step(t == "hp_box_field"    ? "box_field"
                         : t == "hp_index_rule" ? "index_rule"
                                                : "join",
                         op);
        step.args[4] = op.args[3].kind == K::string ? op.args[3] : Arg::imm(0);
        return step;
    }
    if (t == "hp_index_value") {
        auto step = Step("index_value", op);
        step.args[4] = op.args[3];
        return step;
    }
    // These kernels already passed IR layout and address verification.
    if (t == "hp_block_text")
        return Step("block_text", op);
    if (t == "hp_expand_tree" || t == "hp_expand_fold")
        return Step("expand", op);
    if (t == "hp_step_reduce")
        return Step("reduce", op);
    if (t == "hp_byte_select" || t == "hp_byte_select_text") {
        auto step = Step(t == "hp_byte_select" ? "byte_select" : "byte_select_text", op);
        // The verified kernel supplies the complete comparison. The
        // ordinary entry retains the descriptor and all failure sites.
        step.args[4] = op.args[5];
        step.args[5] = {};
        return step;
    }
    // On a u8 scalar or a positional byte vector, bitwise inversion is
    // XOR with 255. Every other width keeps the original operation.
    if (t == "hp_bnot" && op.args[0].kind == K::null) {
        auto step = Step("bxor", op);
        step.args[0] = Arg::imm(byte_word(255));
        return step;
    }
    if (t == "hp_byte_positions")
        return Step("byte_positions", op);
    if (t == "hp_byte_query") {
        auto step = Step("byte_query", op);
        step.args[5] = Arg{};
        return step;
    }
    for (const auto& a : op.args)
        if (a.kind == K::address)
            return Step{};
    // Byte-pair entries are explicitly registered pure functions and
    // can include private providers absent from the public catalog.
    const bool simple = op.args[2].kind == K::null && op.args[4].kind == K::null &&
                        op.args[5].kind == K::null;
    if (simple && standard::byte_pair(t)) {
        auto step = Step("byte_pair", op);
        step.args[2] = Arg::addr("hp_pair_" + t.substr(7));
        step.args[4] = op.args[3];
        return step;
    }
    if (simple && pure_verb(t)) {
        auto step = Step("native", op);
        step.args[2] = Arg::addr(t);
        step.args[4] = op.args[3];
        return step;
    }
    if (!t.starts_with("hp_"))
        return Step{};
    std::string_view name(t);
    name.remove_prefix(3);
    if ((name == "read_field" || name == "field") && op.args[2].kind == K::string) {
        auto step = Step("field", op);
        step.args[1] = Arg::imm(op.args[2].text.size());
        return step;
    } else if (name == "field" || name == "read_field")
        return Step{};
    else if (name.starts_with("fields_") && op.args[2].kind == K::string) {
        // Keep the length beside each name. The names come from the
        // verified sorted constructor, including embedded separators.
        if (name.size() != 8 || name[7] < '1' || name[7] > '4')
            return Step{};
        std::string packed;
        std::string_view keys(op.args[2].text);
        for (int i = 1; i <= name[7] - '0'; ++i) {
            auto end = keys.find('\0');
            auto key = keys.substr(0, end);
            if (key.empty() || key.size() > UINT8_MAX || (end == keys.npos) != (i == name[7] - '0'))
                return Step{};
            packed.push_back(static_cast<char>(key.size()));
            packed += key;
            if (end != keys.npos)
                keys.remove_prefix(end + 1);
        }
        auto step = Step(name, op);
        step.args[2] = Arg::str(std::move(packed));
        return step;
    } else if (name == "append_field")
        name = "with";
    else if (name == "borrow_select")
        name = "select";
    else if ((name == "order_up" || name == "order_down") && op.args[0].kind == K::value &&
             op.args[1].kind == K::value && op.args[0].id() == op.args[1].id()) {
        auto step = Step("sort_integers", op);
        step.args = {op.args[0], Arg::imm(name == "order_down")};
        return step;
    } else if (name == "segment_scalars")
        name = "segment_text";
    else if ((name == "join_tree" || name == "join_fold") && op.args[0].kind == K::null &&
             (op.args[4].text == "boxed" || op.args[4].text.starts_with("bytes:"))) {
        auto sep = op.args[4].text == "boxed" ? std::string{} : op.args[4].text.substr(6);
        auto step = Step("glue", op);
        step.args = {Arg::imm(sep.size()), op.args[1], Arg::str(std::move(sep))};
        return step;
    } else if (name == "join_tree")
        name = "tree";
    else if (name == "tree_or" || name == "tree_and" || name == "tree_xor")
        name = name == "tree_or" ? "fold_or" : name == "tree_and" ? "fold_and" : "fold_xor";
    else if (name == "borrow_utf8")
        name = "pack_bytes";
    else if (name == "consume_take" || name == "borrow_take")
        name = "take";
    else if (name == "consume_drop" || name == "borrow_drop")
        name = "drop";
    else if (name == "expect_tag")
        name = "read_tag";
    else if (name == "same_guard" || name == "different_guard") {
        auto step = Step(name == "same_guard" ? "same" : "different", op);
        step.args[2] = Arg{};
        return step;
    } else if (name == "utf8_guard")
        name = "utf8_test";
    static const std::set<std::string_view> supported{"add",
                                                      "sub",
                                                      "mul",
                                                      "min",
                                                      "max",
                                                      "equal",
                                                      "ne",
                                                      "lt",
                                                      "le",
                                                      "ge",
                                                      "gt",
                                                      "and",
                                                      "or",
                                                      "not",
                                                      "guard",
                                                      "same",
                                                      "different",
                                                      "empty_guard",
                                                      "length",
                                                      "type",
                                                      "form_part",
                                                      "check",
                                                      "record",
                                                      "with",
                                                      "dynamic_field",
                                                      "named_field",
                                                      "probe_exists",
                                                      "probe_value",
                                                      "probe",
                                                      "tagged",
                                                      "read_tag",
                                                      "call",
                                                      "take",
                                                      "drop",
                                                      "join",
                                                      "select",
                                                      "select_field",
                                                      "range",
                                                      "pack_bytes",
                                                      "decode",
                                                      "utf8",
                                                      "utf8_test",
                                                      "lookup",
                                                      "pattern_first",
                                                      "member",
                                                      "show",
                                                      "open",
                                                      "box",
                                                      "widen",
                                                      "neg",
                                                      "band",
                                                      "bor",
                                                      "bxor",
                                                      "positions",
                                                      "reverse",
                                                      "segment_text",
                                                      "slot",
                                                      "field_names",
                                                      "union",
                                                      "dimension",
                                                      "where",
                                                      "where_count",
                                                      "iota",
                                                      "accepts",
                                                      "ravel",
                                                      "each",
                                                      "fold_or",
                                                      "fold_xor",
                                                      "fold_and",
                                                      "tree",
                                                      "shape",
                                                      "typed_where",
                                                      "cut",
                                                      "residue",
                                                      "axes",
                                                      "push",
                                                      "stack",
                                                      "fold_max",
                                                      "fold_mul",
                                                      "virtual_extent",
                                                      "virtual_fill",
                                                      "floor_ratio",
                                                      "reshape",
                                                      "unique",
                                                      "text_join",
                                                      "sample_range",
                                                      "sample_gather"};
    return supported.contains(name) ? Step(name, op) : Step{};
}

} // namespace

// The front end records the unique lexical target of a pure call.
// Only unrestricted arguments can skip selection and lifting tests.
// A closed equation also needs neither an environment nor a self handle.
void remember(Known& known, const Function& fn) {
    using P = Function::Parameters;
    if (fn.parameters == P::truth && fn.code.size() == 2 && fn.code.front().target == "hp_unit" &&
        fn.code.back().action == A::finish && fn.code.back().args[0].id() == fn.code.front().result) {
        known.emplace(fn.symbol, Destination{Context::assertion, fn.parameters});
        return;
    }
    const bool checked = guarded_pattern(fn.parameters);
    if (!checked && fn.parameters != P::unary && fn.parameters != P::binary)
        return;
    auto context = Context::closed;
    for (const auto& op : fn.code) {
        // A recursive child must install its own self binding. The
        // regular caller also restores the parent's binding on return.
        if (op.target == "hp_self" || op.target == "hp_recur") {
            if (checked)
                return;
            context = Context::recursive;
            break;
        }
        if (std::ranges::any_of(op.args, [](const auto& a) { return a.kind == K::value && a.id() == 1; }))
            context = Context::captured;
    }
    known.emplace(fn.symbol, Destination{checked ? Context::checked : context, fn.parameters});
}
Step equation(const Function& fn, const Instruction& op, const Entries& entries, const Known& known) {
    auto site = op.args[3].kind == K::string ? op.args[3] : Arg::imm(0);
    auto dynamic = [&] {
        auto step = Step("dynamic", op);
        step.args[4] = site;
        return step;
    };
    auto call = fn.direct_calls.find(op.result);
    if (call == fn.direct_calls.end())
        return dynamic();
    const auto context = known.find(call->second);
    if (context == known.end())
        return dynamic();
    const auto& [kind, pattern, output] = context->second;
    if (kind == Context::assertion) {
        auto step = Step("assert", op);
        step.args = {op.args[2]};
        return step;
    }
    const auto target = Arg::addr(entries.at(call->second));
    if (kind == Context::closed) {
        auto step = Step("closed", op);
        step.entry = Step::Entry::closed;
        step.output = output;
        step.args[0] = target;
        return step;
    }
    auto step = Step(kind == Context::checked ? "dynamic" : "known", op);
    if (kind == Context::captured || kind == Context::checked) {
        step.entry = Step::Entry::captured;
        step.pattern = pattern;
        step.output = output;
    }
    step.args[4] = target;
    step.args[5] = site;
    return step;
}

// The ordinary countdown and its immediate exit form an optional
// shortcut. The original equation is still present in full. Keep
// independent indexed edits on their own path. Performed loops must
// check the active rule at entry, even before the first request.
static bool counted_prefix(const Function& fn, bool performed) {
    if (!performed && fn.parameters != CallPattern::unary && fn.parameters != CallPattern::binary)
        return false;
    const auto& run = fn.code.front();
    const auto& done = fn.code[1];
    if (run.action != A::call || (run.target != "hp_cycle" && run.target != "hp_indexed_cycle") ||
        !run.result || run.args[2].kind != K::value || run.args[2].id() != 3 ||
        run.args[5].kind != K::address || run.args[5].text != fn.symbol || done.action != A::exit_if ||
        done.args[0].kind != K::value || done.args[0].id() != run.result || done.args[1].kind != K::value ||
        done.args[1].id() != run.result)
        return false;
    for (size_t i = 2; i < fn.code.size(); ++i)
        for (const auto& arg : fn.code[i].args)
            if (arg.kind == K::value && arg.id() == run.result)
                return false;
    return true;
}

Steps plan(const Function& fn, const Entries& entries, const Known& known, unsigned batch) {
    if (fn.visible || fn.values > 240 || fn.code.empty() || fn.code.size() > 260)
        return {};
    if (fn.code.size() == 1) {
        // An equation can be just its left or right argument. Preserve
        // normal selection and binding checks even for this tiny body.
        const auto& op = fn.code.front();
        const auto& value = op.args[0];
        if (op.action == A::finish && op.target.empty() && value.kind == K::value &&
            (value.id() == 2 || value.id() == 3))
            return {Step(Step::Mode::branch, op)};
        return {};
    }
    Steps result;
    result.reserve(fn.code.size());
    std::set<Id> indexed;
    for (const auto& op : fn.code)
        if (op.target == "hp_index_rule" && op.args[0].kind == K::value)
            indexed.insert(op.args[0].id());
    const auto& tail = fn.code[fn.code.size() - 2];
    const bool performed = tail.target == "hp_recur" && tail.args[4].kind == K::string;
    if (counted_prefix(fn, performed)) {
        auto check = Step("countdown", fn.code.front());
        const auto arity = performed ? (tail.args[1].kind == K::null ? 1u : 2u) : 0u;
        check.args = {Arg::value(3), Arg::imm(arity)};
        result.push_back(std::move(check));
        result.emplace_back();
        result.back().mode = Step::Mode::skip;
    }
    for (size_t i = result.size(); i < fn.code.size(); ++i) {
        const auto& op = fn.code[i];
        // A terminal request is eligible only when no post-call check
        // or other instruction could be repeated.
        const bool last = op.action == A::call && i + 1 < fn.code.size() &&
                          fn.code[i + 1].action == A::finish && op.result &&
                          fn.code[i + 1].args[0].id() == op.result;
        if (last && op.target == "hp_recur" &&
            ((op.args[4].kind == K::immediate && !op.args[4].bits) || op.args[4].kind == K::string)) {
            if (op.args[4].kind == K::immediate &&
                (fn.parameters == CallPattern::unary || fn.parameters == CallPattern::binary)) {
                auto step = Step("repeat", op);
                step.args[4] = {};
                step.args[5] = Arg::imm(batch);
                result.push_back(std::move(step));
                continue;
            }
            auto step = Step("recur", op);
            step.args[4] = Arg::imm(op.args[4].kind == K::string ? batch : 0);
            // The batch can transfer to the ordinary tail dispatcher.
            // Retain both source locations in one read-only descriptor.
            step.args[5] =
                step.args[4].bits ? Arg::str(op.args[3].text + '\0' + op.args[4].text) : Arg::imm(0);
            result.push_back(std::move(step));
        } else if (op.target == "hp_rule_p" && indexed.contains(op.result)) {
            // An index can travel in a returned record. Its equation
            // and all its captures must survive this scratch region.
            auto step = Step("owned_rule", op);
            step.args[4] = op.args[3].kind == K::string ? op.args[3] : Arg::imm(0);
            result.push_back(std::move(step));
        } else if (op.target == "hp_call") {
            result.push_back(equation(fn, op, entries, known));
        } else if (op.target == "hp_call_now" || op.target == "hp_io_now") {
            const bool io = op.target == "hp_io_now";
            auto step = Step(io ? (last ? "finish_io" : "io") : (last ? "forward" : "await"), op);
            step.args[5] = io ? Arg::imm(0) : op.args[4];
            step.args[4] = op.args[3];
            if (!last) {
                step.continuation = after_request(fn, i);
                if (!step.continuation)
                    step = Step{};
            }
            result.push_back(std::move(step));
        } else
            result.push_back(lower(op, entries));
    }
    field_updates(fn, result);
    return result;
}

bool prune(const Function& fn, Steps& result) {
    // The graph is acyclic. Keep a method only if some path can
    // finish without encountering an unsupported instruction. Reaching
    // an unhandled effect declines before the operation. For a handled
    // one, its continuation is the sole recovery point after dispatch.
    bool live = false;
    std::map<std::string, bool, std::less<>> labels;
    for (size_t i = result.size(); i-- > 0;) {
        const auto& op = fn.code[i];
        if (result[i].mode == Step::Mode::skip)
            continue;
        if (op.action == A::label)
            labels.emplace(op.target, live);
        else if (op.action == A::jump_if || op.action == A::jump_unless)
            live = live || labels.at(op.target);
        else if (op.action == A::finish && !op.target.empty())
            live = labels.at(op.target);
        else if (op.action != A::call)
            live = true;
        else if (result[i].mode == Step::Mode::decline)
            live = false;
        if (!live && op.action == A::call)
            result[i] = Step{};
    }
    return live;
}
} // namespace hap::x64::value_code
