#include "x64/value_access.hpp"
#include "x64/value_digits.hpp"
#include "x64/value_report.hpp"
#include "x64/value_reads.hpp"

#include <stdexcept>

namespace {
using namespace hap;
using namespace x64::value_code;
using ir::Action;
using ir::Arg;
void check(bool valid) {
    if (!valid)
        throw std::runtime_error("incorrect x64 value leaf");
}

struct Primitive {
    ir::Function function;
    Steps steps;
    Primitive() {
        function.title = "Delta";
        function.symbol = "$delta";
        function.code.push_back({Action::call, 4, "hp_sub", {Arg::value(2), Arg::value(3)}});
        function.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
        steps.emplace_back("sub", function.code[0]);
        steps[0].call = call_info(steps[0].helper);
        steps.emplace_back(Step::Mode::branch, function.code[1]);
    }
    bool generate(obj::Image& image, Arg* result = nullptr) const {
        x64::Report report;
        auto literal = Arg::value(3);
        const auto ok =
            emit_leaf(image, function.symbol, function, steps, false, {function.title, report}, literal);
        if (result)
            *result = literal;
        else
            check(literal.kind == Arg::Kind::null);
        return ok;
    }
};

// A rematerialized constant leaves RAX unchanged. Any actual
// instruction, hidden operand or captured call changes the proof.
Step checked_env(bool typed) {
    Step step;
    step.mode = Step::Mode::guarded_env;
    step.args[0] = Arg::value(2);
    if (typed) {
        step.pattern = CallPattern::integer;
        step.args[2] = Arg::value(3);
        step.args[4] = Arg::addr("$selected");
    } else {
        step.pattern = CallPattern::unary;
        step.helper = "hp_local_inline_env";
        step.args[1] = Arg::addr("$selected");
        step.args[2] = Arg::imm(0);
    }
    return step;
}

void depth_checks() {
    using M = Step::Mode;
    using E = Step::Entry;
    auto run = [](AvailableReads& proof, size_t i, M mode, Step::Entry entry = Step::Entry::dispatch,
                  bool wrapper = false) {
        Step step;
        step.mode = mode;
        step.entry = entry;
        step.in_wrapper = wrapper;
        proof.control(i, {}, step);
        proof.depth(i, step);
        return step.depth_checked;
    };
    AvailableReads calls;
    check(!run(calls, 0, M::self));
    check(!run(calls, 1, M::invoke, E::captured));
    check(!run(calls, 2, M::budget));
    check(run(calls, 3, M::guarded_env));
    check(!run(calls, 4, M::invoke, E::captured, true));
    check(!run(calls, 5, M::invoke, E::closed, true));
    check(run(calls, 6, M::invoke, E::captured, true));
    check(run(calls, 7, M::assert_true));
    auto effect = Step{};
    effect.continuation.emplace();
    calls.control(8, {}, effect);
    check(!run(calls, 9, M::invoke, E::closed, true));
    check(run(calls, 10, M::budget));
    AvailableReads branch;
    branch.control(0, {Action::jump_if, 0, "skipped"}, Step{});
    check(!run(branch, 1, M::budget));
    branch.control(2, {Action::label, 0, "skipped"}, Step{});
    check(!run(branch, 3, M::budget));
    branch.control(4, {Action::jump_if, 0, "merge"}, Step{});
    check(!run(branch, 5, M::invoke, E::closed, true));
    branch.control(6, {Action::label, 0, "merge"}, Step{});
    check(run(branch, 7, M::assert_true));
    check(!run(branch, 8, M::invoke, E::closed, true));
}

void inline_bindings() {
    using M = Step::Mode;
    for (bool typed : {false, true}) {
        ir::Function fn;
        fn.values = 7;
        auto initial = checked_env(typed), later = initial;
        if (typed)
            later.args[2] = Arg::value(5);
        fn.code.push_back({Action::call, 4, "hp_inline_begin", initial.args});
        fn.code.push_back({Action::call, 5, "hp_capture", {Arg::value(4)}});
        fn.code.push_back({Action::call, 6, "hp_inline_begin", later.args});
        fn.code.push_back({Action::call, 7, "hp_capture", {Arg::value(6)}});
        fn.code.push_back({Action::finish, 0, {}, {Arg::value(7)}});
        Steps steps{initial, Step(M::capture, fn.code[1]), later, Step(M::capture, fn.code[3]),
                    Step(M::branch, fn.code[4])};
        auto homes = assign(fn, steps);
        check(!steps[0].depth_checked && steps[2].depth_checked);
        check(homes.output.storage == ReturnStorage::unchanged);
        check(homes.bindings == 1 && steps[2].mode == (typed ? M::guarded_env : M::budget));
        check(steps[3].args[0].id() == 4 && steps[2].args[0].kind == Arg::Kind::null);
        check(!typed || steps[2].args[2].id() == 5);
        check(!homes.slot[6] && !homes.reg[6] && (homes.slot[4] || homes.reg[4]));
    }
    AvailableReads reads;
    auto first = checked_env(false), other = first;
    check(!reads.binding(0, 4, first));
    other.args[0] = Arg::value(3);
    check(!reads.binding(1, 5, other));
    auto dyad = first;
    dyad.pattern = CallPattern::binary;
    dyad.args[2] = Arg::imm(1);
    check(!reads.binding(2, 6, dyad));
    auto different = first;
    different.args[1] = Arg::addr("$other");
    check(!reads.binding(3, 7, different));
    auto effect = Step{};
    effect.continuation.emplace();
    reads.control(4, {}, effect);
    auto resumed = first;
    check(!reads.binding(5, 8, resumed));

    // A private return and an intervening label must retain just
    // the bindings which dominate every incoming edge at the join.
    AvailableReads branch;
    check(!branch.binding(0, 4, first));
    branch.control(1, {Action::jump_if, 0, "arm"}, first);
    check(!branch.binding(2, 5, other));
    branch.control(3, {Action::finish, 0, "join"}, first);
    branch.control(4, {Action::label, 0, "arm"}, first);
    check(!branch.binding(5, 6, different));
    branch.control(6, {Action::finish, 0, "join"}, first);
    branch.control(7, {Action::label, 0, "join"}, first);
    auto reused = first;
    check(branch.binding(8, 7, reused) == 4 && reused.mode == M::budget);
    auto skipped = other, skipped_too = different;
    check(!branch.binding(9, 8, skipped) && !branch.binding(10, 9, skipped_too));
}

struct ForwardingCase {
    ir::Function fn;
    Steps steps;
    ForwardingCase() {
        fn.values = 6;
        fn.code.push_back({Action::call, 4, "hp_length", {Arg{}, Arg::value(3)}});
        fn.code.push_back({Action::call, 5, "hp_number", {Arg::imm(7)}});
        fn.code.push_back({Action::call, 6, "hp_add", {Arg::value(5), Arg::value(4)}});
        fn.code.push_back({Action::finish, 0, {}, {Arg::value(6)}});
        steps.emplace_back("length", fn.code[0]);
        steps.emplace_back(rt::transient::number_word(7));
        steps.emplace_back("add", fn.code[2]);
        steps.emplace_back(Step::Mode::branch, fn.code[3]);
    }
    void verify(bool forwarded) {
        auto homes = assign(fn, steps);
        check((!homes.slot[4] && !homes.reg[4]) == forwarded);
        check((homes.forwarded == 1) == forwarded);
    }
};
void storage() {
    ForwardingCase{}.verify(true);
    ForwardingCase active;
    active.steps[1] = Step("length", active.fn.code[0]);
    active.steps[1].args = {Arg{}, Arg::value(2)};
    active.fn.code[1].target = "hp_length";
    active.fn.code[1].args = active.steps[1].args;
    active.verify(false);
    ForwardingCase captured;
    captured.steps[2].entry = Step::Entry::captured;
    captured.verify(false);
    ForwardingCase live;
    live.steps.back().args[0] = Arg::value(4);
    live.fn.code.back().args[0] = Arg::value(4);
    live.verify(false);
}
} // namespace

void value_leaves() {
    storage();
    depth_checks();
    inline_bindings();
    Primitive p;
    obj::Image image;
    check(p.generate(image));
    // A selected argument is a leaf too, but its result changes on
    // every call. An address into a pooled literal keeps its addend.
    for (auto input : {Arg::imm(42), Arg::value(2), Arg::value(3), Arg::addr("$pooled")}) {
        if (input.kind == Arg::Kind::address)
            input.bits = 17;
        Primitive body;
        body.steps[0].mode = Step::Mode::skip;
        body.steps[1].args = {input};
        obj::Image target;
        Arg result;
        check(body.generate(target, &result));
        if (input.kind == Arg::Kind::value)
            check(result.kind == Arg::Kind::null);
        else
            check(result.kind == input.kind && result.text == input.text && result.bits == input.bits);
    }
    const auto& text = image[obj::Area::text];
    // Two moves followed by a jump. Keep the helper and caller in the
    // platform's argument registers without building a call frame.
#ifdef _WIN32
    check(text.bytes == obj::Bytes{0x48, 0x8b, 0xca, 0x49, 0x8b, 0xd0, 0xe9, 0, 0, 0, 0});
#else
    check(text.bytes == obj::Bytes{0x48, 0x8b, 0xfe, 0x48, 0x8b, 0xf2, 0xe9, 0, 0, 0, 0});
#endif
    check(text.refs.size() == 1 && text.refs[0].kind == obj::Fixup::rel32 && text.refs[0].offset == 7);
    check(image.symbols.at(text.refs[0].symbol).name == "hp_local_sub");
    check(image[obj::Area::procedures].bytes.empty() && image[obj::Area::unwind].bytes.empty());

    // Independently strip the largest possible digit from the spare
    // budget. The multiplication proof must stop at exactly this width.
    check(!digit_limit(1, 0) && !digit_limit(257, 0) && !digit_limit(10, 256));
    for (unsigned base = 2; base <= 256; ++base) {
        for (unsigned offset = 0; offset <= 255; ++offset) {
            uint64_t room = (uint64_t{1} << 60) - 1;
            const auto digit = std::min(base - 1, 255 - offset);
            unsigned count = 0;
            while (count < 32 && room >= digit) {
                room = (room - digit) / base;
                ++count;
            }
            check(count == digit_limit(base, offset));
        }
    }
    for (auto radix : {1u, 2u, 10u, 16u, 127u, 128u, 251u, 256u, 257u}) {
        for (auto bias : {Arg{}, Arg::imm(rt::transient::byte_word(250)),
                          Arg::imm(rt::transient::number_word(2)), Arg::value(2)}) {
            Primitive decode;
            decode.function.values = 4;
            auto& op = decode.function.code[0];
            op.target = "hp_decode_digits";
            op.args = {Arg::value(3), bias, Arg::imm(radix)};
            auto& step = decode.steps[0];
            step = Step("decode_digits", op);
            assign(decode.function, decode.steps);
            const bool known = bias.kind == Arg::Kind::null || (bias.kind == Arg::Kind::immediate &&
                                                                bias.bits == rt::transient::byte_word(250));
            check((step.guarded.kind == Guarded::digits) == (known && radix >= 2 && radix <= 256));
            obj::Image target;
            check(decode.generate(target));
            const auto& machine = target[obj::Area::text];
            check(machine.refs.size() == 1 &&
                  target.symbols.at(machine.refs[0].symbol).name == "hp_local_decode_digits");
            check(machine.refs[0].offset + 4 == machine.bytes.size());
        }
    }
    // The pair guard must leave the helper and its original ABI available
    // on either tag miss. Exercise the normal layout pass as well.
    for (unsigned b = 0; b < 8; ++b)
        for (unsigned a = 0; a < 8; ++a) {
            auto bit = uint64_t{1} << (a + 8 * b);
            bool numeric = a == b && (a == 2 || a == 3 || a == 5);
            auto plain = [](unsigned n) { return n >= 2 && n != 6; };
            check(bool(Guarded::pairs(Guarded::identity) & bit) == (plain(a) && plain(b)));
            check(bool(Guarded::pairs(Guarded::compare) & bit) == numeric);
            check(bool(Guarded::pairs(Guarded::arithmetic) & bit) == numeric);
        }
    Primitive guarded;
    guarded.function.values = 4;
    assign(guarded.function, guarded.steps);
    check(guarded.steps.front().guarded.pair_guard());
    obj::Image fast;
    check(guarded.generate(fast));
    const auto& code = fast[obj::Area::text];
    check(code.refs.size() == 1 && code.refs[0].kind == obj::Fixup::rel32);
    check(code.refs[0].offset > 7 && code.refs[0].offset + 4 == code.bytes.size());
    check(code.bytes[code.refs[0].offset - 1] == 0xe9 &&
          fast.symbols.at(code.refs[0].symbol).name == "hp_local_sub");
    check(fast[obj::Area::procedures].bytes.empty() && fast[obj::Area::unwind].bytes.empty());

    // Flag operands share one full-width check. The fall-through
    // produces a complete word and the miss still has the helper ABI.
    for (const std::string name : {"and", "or", "not"}) {
        const bool unary = name == "not";
        for (unsigned inputs : {1u, 2u, 3u}) {
            if (unary && inputs != CallInfo::second)
                continue;
            Primitive flags;
            flags.function.values = 4;
            auto& op = flags.function.code[0];
            op.target = "hp_" + name;
            if (!(inputs & CallInfo::first))
                op.args[0] = unary ? Arg{} : Arg::imm(rt::transient::yes);
            if (!(inputs & CallInfo::second))
                op.args[1] = Arg::imm(rt::transient::no);
            auto& step = flags.steps[0];
            step = Step(name, op);
            step.call = call_info(step.helper);
            assign(flags.function, flags.steps);
            check(step.guarded.kind == Guarded::logical && step.guarded.operand == inputs);
            obj::Image leaf;
            check(flags.generate(leaf));
            const auto& machine = leaf[obj::Area::text];
            check(machine.refs.size() == 1 &&
                  leaf.symbols.at(machine.refs[0].symbol).name == "hp_local_" + name);
            check(machine.refs[0].offset + 4 == machine.bytes.size());
            check(leaf[obj::Area::procedures].bytes.empty() && leaf[obj::Area::unwind].bytes.empty());
        }
    }

    auto reject = [](auto change) {
        Primitive other;
        change(other.steps[0]);
        obj::Image empty;
        check(!other.generate(empty));
        check(empty.symbols.empty() && empty[obj::Area::text].bytes.empty());
    };
    reject([](auto& step) { step.continuation.emplace(); });
    reject([](auto& step) { step.args[4] = Arg::imm(7); });
    reject([](auto& step) { step.args[5] = Arg::str("tag"); });
    reject([](auto& step) { step.args[0] = Arg::value(1); });
    reject([](auto& step) { step.args[1] = Arg::value(5); });
    reject([](auto& step) { step.args[2] = Arg::value(2); });
    reject([](auto& step) { step.payload = 5; });
    reject([](auto& step) { step.test_only = true; });
    reject([](auto& step) { step.call.leaf = false; });
    reject([](auto& step) { step.entry = Step::Entry::captured; });
    reject([](auto& step) { step.entry = Step::Entry::closed; });
    reject([](auto& step) { step.mode = Step::Mode::gather; });
    reject([](auto& step) { step.in_wrapper = true; });
    p.steps.back().args[0] = Arg::value(2);
    obj::Image empty;
    check(!p.generate(empty) && empty.symbols.empty());
}
