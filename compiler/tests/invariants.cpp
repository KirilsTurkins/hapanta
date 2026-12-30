#include <hapanta/detail/probe.hpp>
#include "ir/program.hpp"
#include "ir/coverage.hpp"
#include "ir/bands.hpp"
#include "x64/loops/linear.hpp"
#include "x64/loops/schedule.hpp"
#include "x64/value_literals.hpp"
#include "x64/value_cases.hpp"
#include "x64/value_decisions.hpp"
#include "x64/value_views.hpp"
#include "x64/value_reads.hpp"
#include "x64/value_bits.hpp"
#include "x64/byte_class.hpp"
#include "x64/value_requests.hpp"
#include "common/byte_window.hpp"
#include "common/form_info.hpp"
#include "common/value_field.hpp"
#include "common/recovery_cost.hpp"
#include "common/record_columns.hpp"
#include "common/host_calls.hpp"
#include "machine/frame.hpp"
#include "object/image.hpp"
#include "schedule/plan.hpp"

#include <cstring>
#ifdef __linux__
#include <elf.h>
#endif
#include <iostream>
#include <map>
#include <random>

void branch_layout();
void transition_blocks();
void value_leaves();

using namespace hap;
using namespace hap::ir;
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
void source_points() {
    Program p;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "$body";
    fn.title = "Label";
    Checkpoint first{"file.hap", "Label", "$file/file", fn.symbol, {2, 5}, {3, 10}, {1, 1}, true};
    p.debug.emit(fn, {}, first);
    first.start = {4, 5};
    first.end = {4, 12};
    first.entry = false;
    p.debug.emit(fn, Arg::value(3), first);
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(3)}});
    verify(p);
    auto rejects = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.debug.points, wrong.functions.front().code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("accepted a corrupt debug site");
    };
    rejects([](auto& sites, auto&) { sites.pop_back(); });
    rejects([](auto& sites, auto&) { sites.push_back(sites.front()); });
    rejects([](auto& sites, auto&) { sites[0].entry = false; });
    rejects([](auto& sites, auto&) { sites[1].entry = true; });
    rejects([](auto& sites, auto&) { sites[0].module.clear(); });
    rejects([](auto& sites, auto&) { sites[0].module.push_back('\0'); });
    rejects([](auto& sites, auto&) { sites[1].module = "$file/other"; });
    rejects([](auto& sites, auto&) { sites[1].declaration = {1, 0}; });
    rejects([](auto& sites, auto&) { sites[1].declaration = {1, 3}; });
    rejects([](auto& sites, auto&) {
        for (auto& site : sites)
            site.declaration = {3, 10};
    });
    rejects([](auto& sites, auto& code) {
        sites[1].file = "other.hap";
        code[1].args[1] = Arg::str(sites[1].file);
    });
    rejects([](auto& sites, auto&) { sites[0].function = "$different"; });
    rejects([](auto& sites, auto& code) {
        sites[0].end = sites[0].start;
        code[0].args[4] = code[0].args[3];
    });
    rejects([](auto&, auto& code) { code[0].args[5] = Arg::imm(0); });
    rejects([](auto&, auto& code) { code[0].args[4] = Arg::imm(0); });
    rejects([](auto&, auto& code) { code[1].args[5] = code[0].args[5]; });
    rejects([](auto&, auto& code) { code[1].args[2] = Arg::str("Other"); });

    for (auto& site : p.debug.points) {
        site.declaration = {};
        site.entry = false;
    }
    p.debug.points[1].file = "other.hap";
    p.debug.points[1].module = "$file/other";
    fn.code[1].args[1] = Arg::str("other.hap");
    verify(p);
    rejects([](auto& sites, auto&) { sites[1].declaration = {0, 1}; });
}
void interval_preimages() {
    using E = ElementOp;
    // Both signs of a slope, all strict boundary residues and biased
    // absolute values. Compare with direct integer arithmetic for each
    // query, including the first values beyond signed-word saturation.
    for (int a = -7; a <= 7; ++a) {
        if (!a)
            continue;
        for (int b = -13; b <= 13; ++b)
            for (int rad = 7; rad <= 63; ++rad) {
                Statistics p;
                p.planes.resize(2);
                p.cells = {{E::read, 0},           {E::read, 1},        {E::sub, 0, 1},
                           {E::constant, 0, 0, a}, {E::mul, 2, 3},      {E::constant, 0, 0, b},
                           {E::add, 4, 5},         {ElementOp::abs, 6}, {E::constant, 0, 0, rad},
                           {E::greater, 7, 8}};
                auto found = BandProof(p).packed(9);
                require(found && !found->inside, "no outside interval");
                auto compare = [&](int x) {
                    const bool member = x >= found->lo && x <= found->hi;
                    require(member == (std::abs(a * x + b) <= rad), "signed interval preimage");
                };
                for (int x = -80; x <= 80; ++x)
                    compare(x);
                compare(-32769);
                compare(32768);
            }
    }
    Statistics p;
    p.planes.resize(2);
    p.cells = {{E::read, 0},        {E::read, 1},           {E::add, 0, 1},
               {ElementOp::abs, 2}, {E::constant, 0, 0, 7}, {E::greater, 3, 4}};
    require(!BandProof(p).packed(5), "an unrelated sum is not a difference");
    p.cells[2].op = E::sub;
    p.cells[4].value = 32767;
    require(!BandProof(p).packed(5), "saturated high endpoint");
    p.cells[4].value = 32766;
    require(BandProof(p).packed(5).has_value(), "last exact high endpoint");
    p.cells[2].op = E::mul;
    require(!BandProof(p).packed(5), "nonlinear predicate");
    p.cells = {{E::read, 0},      {E::read, 1},   {E::sub, 0, 1},      {E::constant, 0, 0, INT32_MIN},
               {E::mul, 3, 2},    {E::mul, 3, 4}, {ElementOp::abs, 5}, {E::constant, 0, 0, 12},
               {E::greater, 6, 7}};
    require(!BandProof(p).packed(8), "coefficient overflow");
    // A compact DAG can have exponentially many paths. A demand
    // that exhausts the proof budget must retain the original graph.
    p.cells.resize(3);
    for (unsigned j = 0; j < 80; ++j)
        p.cells.push_back({E::maximum, j + 2, j + 2});
    p.cells.push_back({E::constant, 0, 0, 7});
    p.cells.push_back({E::greater, 82, 83});
    require(!BandProof(p).packed(84), "unbounded preimage walk");
}

void shared_extent_checks() {
    using C = LoopOp;
    using x64::loops::Schedule;
    LoopPlan p;
    p.inputs = {{{3, "n"}}, {{3, "m"}}};
    p.outputs.push_back({loop::Element::integer});
    p.code.insert(p.code.end(), {{C::field},
                                 {C::field, 0, 0, 0, 1},
                                 {C::literal},
                                 {C::ge, 1, 3},
                                 {C::check, 4},
                                 {C::local, 1},
                                 {C::range, 1},
                                 {C::next},
                                 {C::publish, 1}});
    auto check = [&](bool merged) {
        require(p.valid(), "shared extent fixture");
        const auto plan = Schedule(p, 10);
        require((plan.covered == 1) == merged && plan.values[5].omit == merged, "extent guard coverage");
    };
    check(true);
    p.code[4].op = C::gt;
    check(false); // zero is a valid extent
    p.code[3].value = -1;
    check(true);
    p.code[4] = {C::le, 1, 3};
    p.code[3].value = loop::fuel;
    check(true);
    p.code[4].op = C::lt;
    check(false);
    p.code[4] = {C::le, 3, 1};
    p.code[3].value = 0;
    check(true); // reversed operands
    p.code[7].a = 2;
    check(false); // different extent
    p.code[7].a = 1;
    p.code[6] = {C::add, 1, 2};
    check(false); // calculation between proof and consumer
    p.code[6] = {C::when, 1};
    p.code.insert(p.code.begin() + 9, {C::end});
    check(false); // the range can be bypassed
}

void conditional_slots() {
    using C = LoopOp;
    using T = loop::Element;
    using x64::loops::Schedule;
    LoopPlan p;
    p.inputs = {{{3, "n"}, T::integer}, {{3, "left"}, T::i32, 1}, {{3, "right"}, T::i32, 1}};
    p.outputs.push_back({T::integer});
    p.code.insert(p.code.end(), {{C::field},
                                 {C::address, 0, 0, 0, 1},
                                 {C::address, 0, 0, 0, 2},
                                 {C::literal},
                                 {C::literal, 0, 0, 0, 1},
                                 {C::local, 4},
                                 {C::local, 4}});
    auto append = [&](unsigned column) {
        auto i = unsigned(p.code.size());
        p.code.insert(p.code.end(), {{C::range, 1},
                                     {C::read, 2, i},
                                     {C::lt, i + 1, 6},
                                     {C::when, i + 2},
                                     {C::otherwise},
                                     {C::read, column, i},
                                     {C::add, 7, 5},
                                     {C::assign, 6, i + 5},
                                     {C::assign, 7, i + 6},
                                     {C::end},
                                     {C::next}});
    };
    append(3);
    p.code.push_back({C::publish, 7});
    require(p.valid(), "conditional schedule fixture");
    const Schedule plain(p, 0), single(p, 10);
    require(plain.gates.empty() && !plain.reclaimed && !plain.values[8].omit,
            "retain a spilled conditional body");
    require(single.gates.size() == 1 && single.slots == 5 && single.reclaimed >= 2 &&
                single.slots + single.reclaimed == plain.slots,
            "conditional physical slots");
    // All five names (extent, two input columns and two mutable
    // locals) coexist at the back edge even for an empty traversal.
    unsigned occupied = 0;
    for (unsigned id : {1u, 2u, 3u, 6u, 7u}) {
        auto slot = single.values[id].slot;
        require(slot < single.slots && !(occupied & (1u << slot)), "overlapping conditional operands");
        occupied |= 1u << slot;
    }
    p.code.pop_back();
    p.code.push_back({C::copy, 6}); // the first result survives a second traversal
    append(2);
    p.code.push_back({C::add, 19, 7});
    p.code.push_back({C::publish, 31});
    require(p.valid(), "adjacent conditional schedule fixture");
    const Schedule pair(p, 10);
    require(pair.gates.size() == 2 && pair.gates[1].tests == pair.gates[1].replacements &&
                pair.gates[0].end < 19 && pair.gates[1].begin > 19,
            "select two independent conditional ranges");
    for (unsigned id : {1u, 2u, 6u, 7u})
        require(pair.values[id].slot != pair.values[19].slot, "live result across a fused range");
    // Toggling one increment removes only the second fast path.
    p.code[26].op = C::sub;
    require(p.valid(), "ordinary second traversal");
    const Schedule mixed(p, 10);
    require(mixed.gates.size() == 1 && !mixed.values[20].omit && !mixed.values[26].omit,
            "retain the unrelated ordinary loop");
}

void affine_bounds() {
    using C = LoopOp;
    using T = loop::Element;
    using x64::loops::proof::Linear;
    LoopPlan p;
    p.inputs = {{{3, "raw"}, T::u8, 1}, {{3, "other"}, T::u8, 1}};
    p.work.push_back({T::u8, 0, 1, 0, 3});
    p.outputs.push_back({T::integer});
    p.code.insert(p.code.end(), {{C::field},               // 1. length
                                 {C::literal, 0, 0, 0, 3}, // 2. stride
                                 {C::literal, 0, 0, 0, 5}, // 3. header
                                 {C::literal, 0, 0, 0, 1},
                                 {C::sub, 1, 3},
                                 {C::quotient, 5, 2}, // 6. complete rows
                                 {C::field, 0, 0, 0, 2},
                                 {C::range, 6}, // 8. i
                                 {C::mul, 2, 8},
                                 {C::add, 9, 3},
                                 {C::add, 10, 2}, // 11. one past row
                                 {C::sub, 11, 4},
                                 {C::add, 4, 8},
                                 {C::local, 13},
                                 {C::copy, 14},
                                 {C::assign, 14, 1},
                                 {C::next},
                                 {C::publish, 6}});
    require(p.valid(), "affine row fixture");
    for (unsigned stride = 1; stride <= 31; ++stride)
        for (int header = 0; header <= 40; ++header) {
            p.code[2].value = stride;
            p.work[0].divisor = stride;
            p.code[3].value = header;
            Linear proof(p);
            require(proof.in_port(12, 0) && !proof.in_port(11, 0), "last byte of a complete row");
            require(!proof.in_port(12, 1), "different immutable lengths");
            require(proof.in_port(8, 2) && proof.ordered(13, 7, false), "ordinal fits its result");
            require(!proof.ordered(14, 15, false) && !proof.ordered(15, 14, false),
                    "a snapshot is distinct from its mutable source");
            if (!header)
                require(!proof.in_port(13, 2) && !proof.ordered(13, 7, true), "one past the last output");
        }
    p.work[0].minimum = 1024;
    require(!Linear(p).in_port(8, 2), "optional allocation may be absent");
    p.work[0].minimum = 0;
    p.work[0].port = 1;
    require(!Linear(p).in_port(8, 2), "scratch derived from another port");
    p.code[2].value = INT64_MAX;
    p.code[3].value = INT64_MIN;
    require(!Linear(p).in_port(12, 0), "unrepresentable affine coefficients");
    p.code[2].value = INT32_MAX;
    p.code[3].value = INT32_MAX;
    require(!Linear(p).in_port(12, 0), "large products widen the proof domain");
}
void written_outputs() {
    using C = LoopOp;
    using S = ByteSpan::Kind;
    using T = loop::Element;
    LoopPlan p;
    p.inputs.push_back({{3, "bytes"}, T::u8, 1});
    p.work.push_back({T::u8, 65536});
    p.outputs.push_back({T::u8, {}, 0});
    ByteSpan text{S::literal};
    text.dst = 1;
    text.text = "abc";
    p.spans.push_back(text);
    p.code.insert(p.code.end(), {{C::literal},
                                 {C::field},
                                 {C::local, 1},
                                 {C::range, 2},
                                 {C::span, 3},
                                 {C::assign, 3, 5},
                                 {C::next},
                                 {C::copy, 3},
                                 {C::publish, 8}});
    require(p.valid() && written_prefixes(p) == 1, "full prefix after repeated writes");
    auto no_proof = [](const LoopPlan& q, const char* message) {
        require(q.valid() && !written_prefixes(q), message);
    };
    auto changed = p;
    changed.code[1].value = 1;
    no_proof(changed, "output begins with an unwritten byte");
    changed = p;
    changed.code[5].a = 2;
    no_proof(changed, "arbitrary position before the first write");
    changed = p;
    changed.code[6].b = 2;
    no_proof(changed, "uncertified cursor assignment inside a loop");
    changed = p;
    changed.code[8] = {C::choose, 2, 3, 1};
    require(changed.valid() && written_prefixes(changed) == 1, "two safe result lengths");
    changed.code[8].c = 2;
    no_proof(changed, "one possible result length comes from the input");
    changed = p;
    changed.spans[0].kind = S::copy;
    changed.spans[0].src = 1;
    changed.code[5] = {C::span, 1, 2, 3};
    no_proof(changed, "indirect read through another byte span");
    changed = p;
    changed.code.insert(changed.code.begin() + 8, {{C::address, 0, 0, 0, 1}, {C::read, 8, 1}});
    changed.code.back().a = 10;
    no_proof(changed, "an ordinary read may precede the first output");
}
void private_indexes() {
    using C = LoopOp;
    using T = loop::Element;
    LoopPlan p;
    p.inputs = {{{3, "id"}, T::i32, 1}, {{3, "amount"}, T::i32, 1}};
    p.work.push_back({T::i64, 512});
    p.aggregates.push_back({Aggregate::Kind::grouped_max});
    p.outputs.push_back({T::i32});
    p.code.insert(p.code.end(),
                  {{C::address}, {C::address, 0, 0, 0, 1}, {C::aggregate, 1, 2}, {C::publish, 3}});
    require(p.valid(), "private bucket set");
    auto changed = p;
    changed.code.insert(changed.code.end() - 1, {C::aggregate, 1, 2});
    require(!changed.valid(), "two aggregates share private counters");
    changed = p;
    changed.code.insert(changed.code.end() - 1, {{C::address, 0, 0, 0, 2}, {C::read, 4, 3}});
    require(!changed.valid(), "a private word is observed");
    changed = p;
    changed.code.pop_back();
    changed.code.pop_back();
    changed.code.insert(changed.code.end(),
                        {{C::field}, {C::range, 3}, {C::aggregate, 1, 2}, {C::next}, {C::publish, 3}});
    require(!changed.valid(), "repeated accumulation into the same allocation");
    p.work[0].type = T::i32;
    p.aggregates[0].kind = Aggregate::Kind::reindexed;
    p.code[3].c = 1;
    require(p.valid(), "private index");
    p.outputs[0].space = 0;
    require(!p.valid(), "a private index cannot be a public column");
}
void record_literals() {
    using namespace x64::value_code;
    using namespace rt::transient;
    using Mode = x64::value_code::Step::Mode;
    auto pair = [](Id left, Id right, std::string_view a, std::string_view b) {
        std::string keys;
        for (auto name : {a, b}) {
            auto code = field_code(name);
            keys.append(reinterpret_cast<const char*>(&code), sizeof(code));
            if (code & full_name)
                keys.append(name);
        }
        x64::value_code::Step step;
        step.mode = Mode::record;
        step.literal = 2;
        step.helper = "hp_local_fields_2";
        step.args = {Arg::value(left), Arg::value(right), Arg::str(keys)};
        return step;
    };
    Function fn;
    Steps steps;
    auto add = [&](x64::value_code::Step step) {
        auto id = ++fn.values;
        fn.code.push_back({Action::call, id, step.helper, step.args});
        steps.push_back(std::move(step));
        return id;
    };
    auto number = add(x64::value_code::Step(number_word(17)));
    auto text = add(x64::value_code::Step(
        "literal", {Action::call, 0, "hp_text", {Arg::str("word"), Arg{}, Arg::imm(0)}}));
    auto leaf = add(pair(number, text, "a", "long-label"));
    auto copy = add(pair(number, text, "a", "long-label"));
    add(pair(leaf, copy, "a", "b"));
    add(pair(text, number, "a", "long-label"));
    auto length =
        add(x64::value_code::Step("length", {Action::call, 0, "hp_length", {Arg{}, Arg::value(3)}}));
    auto answer = add(pair(leaf, length, "a", "dynamic"));
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(answer)}});
    steps.emplace_back(Mode::branch, fn.code.back());
    obj::Image image;
    LiteralPool pool;
    auto original = steps;
    require(pool.collect(image, fn, steps).records == 4, "literal record count");
    require(steps[2].mode == Mode::alias && steps[2].args[0].bits == object_tag &&
                steps[2].args[0].text == steps[3].args[0].text &&
                steps[2].args[0].text != steps[5].args[0].text && steps[7].mode == Mode::record,
            "literal record value identity or dynamic member");
    const auto& data = image[obj::Area::data];
    const auto base = image.symbols.at(data.refs.at(0).symbol).offset;
    auto read = [&](size_t offset) {
        Word x;
        std::memcpy(&x, data.bytes.data() + base + offset, sizeof(x));
        return x;
    };
    const auto info = read(0);
    require(base % alignof(Node) == 0 && (info & 0xffff) == static_cast<unsigned>(Layout::fields) &&
                (info >> 32) == 2 && RecoveryCost::read(uint16_t(info >> 16)).visits == 3 &&
                read(8) == sizeof(Node),
            "literal record header");
    require(read(16) == field_code("a") && !read(24) && read(32) == number_word(17) &&
                read(40) == field_code("long-label") && read(48) == 16 && read(56) == object_tag,
            "literal key or child addend");
    const std::array<unsigned, 4> offsets{8, 24, 48, 56};
    for (size_t i = 0; i < offsets.size(); ++i)
        require(data.refs.at(i).kind == obj::Fixup::address64 && data.refs.at(i).offset == base + offsets[i],
                "literal record relocation");
    require(data.refs.at(1).symbol == data.refs.at(2).symbol &&
                image.symbols.at(data.refs.at(3).symbol).name == steps[1].args[0].text,
            "literal member targets");
    const auto visits = RecoveryCost::read(steps[4].recovery);
    require(visits.visits == 7 && visits.depth == 2, "shared record counts once per occurrence");
    const auto before = data.bytes.size();
    require(pool.collect(image, fn, original).records == 4 && before == data.bytes.size(),
            "cross-method record reuse");
    assign(fn, steps);
    const auto dynamic = RecoveryCost::read(steps[7].recovery);
    require(dynamic.visits == 5 && dynamic.depth == 2, "dynamic parent must charge its full static subtree");
}

void shared_selections() {
    using namespace x64::value_code;
    using S = x64::value_code::Step;
    enum Change {
        same,
        binding,
        target,
        arity,
        wrapper,
        checked,
        dispatch,
        edge,
        request,
        unknown,
        constant,
        address,
        checkpoint,
        interleaved
    };
    for (bool dyad : {false, true})
        for (auto change : {same, binding, target, arity, wrapper, checked, dispatch, edge, request, unknown,
                            constant, address, checkpoint, interleaved}) {
            AvailableReads reads;
            Homes homes;
            std::array<S, 4> steps;
            for (size_t i = 0; i < steps.size(); ++i) {
                auto& s = steps[i];
                auto op = ir::Instruction{Action::call, 4, "hp_call", {}};
                s.mode = S::Mode::invoke;
                s.entry = S::Entry::captured;
                s.helper = "hp_local_known";
                s.pattern = dyad ? CallPattern::binary : CallPattern::unary;
                s.args = {Arg::value(1), dyad ? Arg::value(2) : Arg{}, Arg::value(3), Arg{},
                          Arg::addr("target")};
                if (change == interleaved)
                    s.args[0] = Arg::value(static_cast<Id>(1 + i % 2));
                else if (i == 1) {
                    switch (change) {
                    case binding:
                        s.args[0] = Arg::value(2);
                        break;
                    case target:
                        s.args[4] = Arg::addr("another");
                        break;
                    case arity:
                        s.args[1] = dyad ? Arg{} : Arg::value(2);
                        break;
                    case wrapper:
                        s.in_wrapper = true;
                        break;
                    case checked:
                        s.pattern = CallPattern::integer;
                        break;
                    case dispatch:
                        s.entry = S::Entry::dispatch;
                        break;
                    case edge:
                        op.action = Action::label;
                        s.mode = S::Mode::skip;
                        break;
                    case request:
                        op.target = "hp_call_now";
                        s.mode = S::Mode::skip;
                        break;
                    case unknown:
                        s.helper = "hp_local_dynamic";
                        break;
                    case constant:
                        s.args[0] = Arg::imm(0);
                        break;
                    case address:
                        s.args[4].bits = 1;
                        break;
                    case checkpoint:
                        s.continuation.emplace();
                        break;
                    default:
                        break;
                    }
                }
                reads.control(i, op, s);
                reads.selection(s, homes);
            }
            auto barrier = change == edge || change == request || change == checkpoint;
            require(homes.selections == (change == interleaved ? 2u : 1u), "unneeded binding homes");
            require(!steps[0].reuse_selection && bool(steps[0].selection_slot) == !barrier,
                    "initial binding");
            require(steps[1].reuse_selection == (change == same), "incorrect selector reuse");
            require(steps[2].reuse_selection == !barrier && steps[3].reuse_selection,
                    "selector reuse after edge");
            require(steps[3].selection_slot == (change == interleaved ? 2u : 1u), "binding home collision");
            for (const auto& step : steps)
                require(step.depth_checked == step.reuse_selection, "wrong entry depth proof");
        }
}

void storage_exits() {
    using namespace x64::value_code;
    using namespace rt::transient;
    using Step = x64::value_code::Step;
    using Mode = Step::Mode;
    // Force an allocation on every path. Exit order must not affect
    // the meet, including a third return that could be a view.
    auto sample = [](Arg first, Arg second, Arg last) {
        Function fn;
        fn.values = 4;
        Steps steps;
        auto& step = steps.emplace_back();
        step.mode = Mode::record;
        step.helper = "hp_local_fields_1";
        step.literal = 1;
        auto key = field_code("n");
        step.args = {Arg::value(3), Arg{},
                     Arg::str(std::string(reinterpret_cast<const char*>(&key), sizeof(key)))};
        fn.code.push_back({Action::call, 4, step.helper, step.args});
        fn.code.push_back({Action::exit_if, 0, {}, {Arg::value(2), first}});
        steps.emplace_back(Mode::branch, fn.code.back());
        fn.code.push_back({Action::exit_unless, 0, {}, {Arg::value(2), second}});
        steps.emplace_back(Mode::branch, fn.code.back());
        fn.code.push_back({Action::finish, 0, {}, {last}});
        steps.emplace_back(Mode::branch, fn.code.back());
        return assign(fn, steps).output;
    };
    auto pooled = Arg::addr("$static");
    pooled.bits = object_tag;
    auto bad = pooled;
    bad.bits = 0;
    auto fresh = Arg::value(4);
    auto scalar = Arg::imm(number_word(1));
    auto arbitrary = Arg::value(3);
    std::array<Arg, 5> outcomes = {scalar, pooled, fresh, arbitrary, bad};
    for (size_t a = 0; a < outcomes.size(); ++a)
        for (size_t b = 0; b < outcomes.size(); ++b)
            for (size_t c = 0; c < outcomes.size(); ++c) {
                auto info = sample(outcomes[a], outcomes[b], outcomes[c]);
                auto expect = ReturnStorage::reset;
                if (std::max({a, b, c}) >= 3)
                    expect = ReturnStorage::inspect;
                else if (std::max({a, b, c}) == 2)
                    expect =
                        (a == 1 || b == 1 || c == 1) ? ReturnStorage::mixed_records : ReturnStorage::records;
                require(info.storage == expect, "storage result alternatives");
                require((info.tag == Tag::integer) == (a == 0 && b == 0 && c == 0),
                        "storage alternatives scalar tag");
            }
}

void vector_literals() {
    using namespace x64::value_code;
    using Mode = x64::value_code::Step::Mode;
    using namespace rt::transient;
    auto literal = [](std::string type, size_t n, std::string payload) {
        Instruction op{};
        op.target = "hp_array_literal";
        std::string raw(1, 1);
        raw.append(reinterpret_cast<const char*>(&n), sizeof(n));
        raw += payload;
        op.args[0] = Arg::str(raw);
        op.args[1] = Arg::imm(raw.size());
        op.args[2] = Arg::str(type);
        return sequence(op);
    };
    const std::string zeros(8, '\0');
    auto integer = literal("ℤ", 1, zeros);
    auto text = literal("text", 1, zeros);
    auto indices = literal("u32", 2, zeros);
    auto flags = literal("flag", 2, std::string("\x00\x01", 2));
    require(flags.mode == Mode::vector_literal &&
                literal("flag", 2, std::string("\0\2", 2)).mode == Mode::decline &&
                literal("flag", 1, zeros).mode == Mode::decline &&
                literal("flag", 65, std::string(65, 1)).mode == Mode::decline,
            "canonical flag literals");
    require(integer.mode == Mode::vector_literal && text.mode == integer.mode && indices.mode == integer.mode,
            "eligible array literals");
    require(literal("ℤ", 2, zeros).mode == Mode::decline && literal("u32", 1, zeros).mode == Mode::decline &&
                literal("ℤ", 65, std::string(65 * 8, 0)).mode == Mode::decline &&
                literal("text", 1, zeros + "x").mode == Mode::decline &&
                literal("text", 1, std::string(8, 'x')).mode == Mode::decline,
            "invalid vector lengths");
    auto raw = zeros;
    raw[0] = 3;
    raw.append("a\0b", 3);
    auto embedded = literal("text", 1, raw);
    auto entries = text_entries(embedded);
    require(entries && (*entries)[0] == std::string_view("a\0b", 3), "byte-counted literal spelling");
    obj::Image image;
    LiteralPool pool;
    Steps steps{integer, text, integer, indices, embedded, flags};
    Function fn{};
    fn.values = 6;
    fn.code.resize(fn.values);
    for (unsigned i = 0; i < fn.values; ++i)
        fn.code[i].result = i + 1;
    auto report = pool.collect(image, fn, steps);
    require(report.vectors == 6 && report.dimensions == 0, "literal pool counts");
    auto address = [&](size_t i) -> const std::string& {
        const auto& step = steps.at(i);
        require(step.mode == Mode::alias && step.args[0].kind == Arg::Kind::address &&
                    step.args[0].bits == object_tag,
                "read-only tagged address");
        return step.args[0].text;
    };
    require(address(0) == address(2) && address(0) != address(1) && address(0) != address(3) &&
                address(1) != address(4),
            "typed vector deduplication");
    const auto& data = image[obj::Area::data];
    require(data.refs.size() == 7, "one pointer per descriptor and spelling");
    require(data.bytes[data.bytes.size() - 2] == 0 && data.bytes.back() == 1, "flag byte payload");
    for (const auto& item : data.refs)
        require(item.kind == obj::Fixup::address64 && item.offset % 8 == 0, "aligned vector pointer");
    Steps next{flags, integer};
    const auto before = data.bytes.size();
    fn.code.resize(2);
    require(pool.collect(image, fn, next).vectors == 2 && before == data.bytes.size() &&
                data.refs.size() == 7,
            "vector reuse across functions");
}
void data_relocations() {
    obj::Image image;
    const auto source = image.string("input");
    auto& data = image[obj::Area::data];
    while (data.bytes.size() % 8)
        data.bytes.push_back(0);
    image.define("descriptor", obj::Area::data);
    image.reference(obj::Area::data, source, obj::Fixup::address64, 2);
    image.reference(obj::Area::data, "descriptor", obj::Fixup::address64, 8);
    image.reference(obj::Area::data, "descriptor", obj::Fixup::rel32, 3);
#ifdef _WIN32
    image.reference(obj::Area::data, source, obj::Fixup::rva, 4);
    require(data.bytes.size() == 32 && data.refs.size() == 4, "relocation widths");
    const auto file = obj::coff(image);
    auto read = [&](size_t at, unsigned length) {
        uint64_t value = 0;
        for (unsigned i = 0; i < length; ++i)
            value |= uint64_t(file.at(at + i)) << (8 * i);
        return value;
    };
    constexpr size_t section = 20 + 40;
    const auto start = read(section + 20, 4);
    const auto reloc = read(section + 24, 4);
    require(read(section + 32, 2) == 4 && read(start + 8, 8) == 2 && read(start + 16, 8) == 8 &&
                read(start + 24, 4) == 3 && read(start + 28, 4) == 4,
            "read-only relocation addends");
    constexpr unsigned offsets[] = {8, 16, 24, 28}, types[] = {1, 1, 4, 3}, symbols[] = {0, 1, 1, 0};
    for (size_t i = 0; i < 4; ++i) {
        const auto entry = reloc + 10 * i;
        require(read(entry, 4) == offsets[i] && read(entry + 4, 4) == symbols[i] &&
                    read(entry + 8, 2) == types[i],
                "x64 COFF relocation");
    }
    // A pointer fixup must not fit in the final 32-bit field.
    data.refs.back().kind = obj::Fixup::address64;
    bool caught = false;
    try {
        (void)obj::coff(image);
    } catch (const std::logic_error&) {
        caught = true;
    }
    require(caught, "truncated pointer relocation");
#else
    const auto file = obj::elf(image);
    const auto read = [&]<class T>(size_t offset) {
        require(offset <= file.size() && sizeof(T) <= file.size() - offset, "truncated ELF field");
        T value{};
        std::memcpy(&value, file.data() + offset, sizeof(value));
        return value;
    };
    const auto header = read.operator()<Elf64_Ehdr>(0);
    require(header.e_machine == EM_X86_64 && header.e_type == ET_REL &&
                header.e_shentsize == sizeof(Elf64_Shdr),
            "ELF object header");
    const auto section = [&](size_t index) {
        require(index < header.e_shnum, "missing ELF section");
        return read.operator()<Elf64_Shdr>(header.e_shoff + index * sizeof(Elf64_Shdr));
    };
    // These are the only three relocations in the image. Pick the
    // section by type and size so section ordering can vary.
    Elf64_Shdr rel{};
    for (size_t i = 0; i < header.e_shnum; ++i) {
        const auto candidate = section(i);
        if (candidate.sh_type == SHT_RELA && candidate.sh_size)
            rel = candidate;
    }
    require(rel.sh_entsize == sizeof(Elf64_Rela) && rel.sh_size == 3 * sizeof(Elf64_Rela) &&
                section(rel.sh_link).sh_type == SHT_SYMTAB,
            "ELF64 relocation table");
    const auto bytes = section(rel.sh_info);
    require(bytes.sh_addralign == 64 && bytes.sh_size == 28 && (bytes.sh_flags & SHF_WRITE),
            "relocatable constants");
    constexpr unsigned offsets[] = {8, 16, 24}, types[] = {R_X86_64_64, R_X86_64_64, R_X86_64_PC32};
    constexpr unsigned symbols[] = {1, 2, 2};
    constexpr int addends[] = {2, 8, -1};
    for (size_t i = 0; i != 3; ++i) {
        const auto entry = read.operator()<Elf64_Rela>(rel.sh_offset + i * sizeof(Elf64_Rela));
        require(entry.r_offset == offsets[i] && ELF64_R_SYM(entry.r_info) == symbols[i] &&
                    ELF64_R_TYPE(entry.r_info) == types[i] && entry.r_addend == addends[i],
                "ELF64 relocation type, symbol or bias");
        require(!read.operator()<uint32_t>(bytes.sh_offset + offsets[i]), "duplicate in-place addend");
    }
    for (auto bad : {obj::Fixup::address64, obj::Fixup::rva}) {
        data.refs.back().kind = bad;
        bool caught = false;
        try {
            (void)obj::elf(image);
        } catch (const std::logic_error&) {
            caught = true;
        }
        require(caught, "unsupported or truncated ELF relocation");
    }
#endif
}
void vector_saves() {
    const std::array<obj::RegisterSave, 2> pair{{{6, 10, 16}, {15, 15, 32}}};
    obj::Image image;
    image.frame("small", 30, 4, 56, pair);
#ifdef _WIN32
    const obj::Bytes expected{1, 15, 5, 0, 15, 0xf8, 2, 0, 10, 0x68, 1, 0, 4, 0x62, 0, 0};
    require(image[obj::Area::unwind].bytes == expected, "vector saves or padding for a small frame");
    obj::Image pages, large, far_image;
    pages.frame("pages", 64, 13, 4104);
    large.frame("large", 64, 13, 524296);
    const std::array<obj::RegisterSave, 1> distant{{{6, 21, 1048576}}};
    far_image.frame("distant", 64, 13, 1048600, distant);
    require(pages[obj::Area::unwind].bytes == obj::Bytes{1, 13, 2, 0, 13, 1, 1, 2}, "page probe allocation");
    require(large[obj::Area::unwind].bytes == obj::Bytes{1, 13, 3, 0, 13, 0x11, 8, 0, 8, 0, 0, 0},
            "wide allocation");
    require(far_image[obj::Area::unwind].bytes ==
                obj::Bytes{1, 21, 6, 0, 21, 0x69, 0, 0, 16, 0, 13, 0x11, 24, 0, 16, 0},
            "far vector save");
    const std::array<obj::RegisterSave, 2> integer{{{3, 9, 0, true}, {12, 14, 8, true}}};
    obj::Image saved;
    saved.frame("saved", 55, 4, 24, integer);
    require(saved[obj::Area::unwind].bytes ==
                obj::Bytes{1, 14, 5, 0, 14, 0xc4, 1, 0, 9, 0x34, 0, 0, 4, 0x22, 0, 0},
            "integer saves or padding for a small frame");
#else
    const auto frame_rules = [](obj::Image& image, obj::Bytes expected) {
        const auto& frames = image[obj::Area::unwind];
        // CIE (24 bytes), then FDE length, CIE link, PC, size and
        // augmentation length (17 bytes). Check the actual register rules.
        require(frames.refs.size() == 1 && frames.refs[0].offset == 32 &&
                    frames.refs[0].kind == obj::Fixup::rel32 && frames.bytes.size() >= 41 + expected.size() &&
                    std::equal(expected.begin(), expected.end(), frames.bytes.begin() + 41),
                "incorrect DWARF frame or register save");
    };
    frame_rules(image, {0x44, 0x0e, 64, 0x46, 0x97, 6, 0x45, 0xa0, 4});
    obj::Image pages, large, saved;
    pages.frame("pages", 64, 13, 4104);
    large.frame("large", 64, 13, 524296);
    frame_rules(pages, {0x4d, 0x0e, 0x90, 0x20});
    frame_rules(large, {0x4d, 0x0e, 0x90, 0x80, 0x20});
    const std::array<obj::RegisterSave, 2> integer{{{3, 9, 0, true}, {12, 14, 8, true}}};
    saved.frame("saved", 55, 4, 24, integer);
    frame_rules(saved, {0x44, 0x0e, 32, 0x45, 0x83, 4, 0x45, 0x8c, 3});
#endif
    auto reject = [&](obj::RegisterSave bad) {
        auto wrong = pair;
        wrong[1] = bad;
        try {
            obj::Image broken;
            broken.frame("bad", 300, 4, 56, wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid nonvolatile save was accepted");
    };
    reject({5, 15, 32});       // volatile
    reject({16, 15, 32});      // unencodable
    reject({6, 15, 32});       // repeated register
    reject({7, 15, 16});       // repeated slot
    reject({7, 15, 24});       // unaligned
    reject({7, 15, 48});       // overlaps return address
    reject({7, 8, 32});        // out of instruction order
    reject({7, 256, 32});      // too long for prologue length
    reject({4, 15, 8, true});  // stack pointer
    reject({10, 15, 8, true}); // volatile integer register
    reject({6, 15, 24, true}); // overlaps a saved vector
}
void profiles() {
    const unsigned cpuid = (7u << 26) | (1u << 12) | (1u << 23);
    const unsigned ext = (1u << 5) | (1u << 16) | (1u << 31);
    auto active = host::decode(cpuid, ext, 0xe6, true, true, true);
    require(active.avx512f && active.avx512vl && active.fma && active.avx2, "all supported");
    require(active.popcnt && !host::decode(cpuid & ~(1u << 23), ext, 0xe6, true, true, true).popcnt,
            "POPCNT requires independent support");
    for (auto off : {26, 27, 28}) {
        auto reduced = host::decode(cpuid & ~(1u << off), ext, 0xe6, true, true, true);
        require(!reduced.avx && !reduced.avx2 && !reduced.fma && !reduced.avx512f, "incomplete CPUID");
    }
    for (unsigned xcr = 0; xcr < 256; ++xcr) {
        auto features = host::decode(cpuid, ext, xcr, true, true, true);
        require(features.avx == ((xcr & 6) == 6) && features.avx512vl == ((xcr & 0xe6) == 0xe6),
                "OS vector state");
    }
    auto narrow = host::decode(cpuid, ext, 0xe6, true, false, false);
    auto common = host::intersect(active, narrow);
    require(common.avx && common.fma && !common.avx2 && !common.avx512f && !common.avx512vl,
            "mixed CPU intersection");
    require(!host::decode(cpuid, ext, 0xe6, false, true, true).avx512f, "OS veto");
    require(!host::decode(cpuid, ext & ~(1u << 31), 0xe6, true, true, true).avx512vl,
            "VL flag is independent");
}
void scheduling() {
    Kernel k;
    k.nodes = {{Op::left}, {Op::right}, {Op::add, 0, 1}, {Op::mul, 2, 2}};
    k.result = 3;
    require(schedule::prefer_aligned_packs(k), "alignment-sensitive map");
    require(!schedule::cached_map_limit(4, 0), "unknown L1 data cache");
    require(!schedule::cached_map_limit(4, 4096), "too small for grouping");
    require(schedule::cached_map_limit(4, 48u << 10) == 4096, "three f32 streams");
    require(schedule::cached_map_limit(8, 48u << 10) == 2048, "three f64 streams");
    require(schedule::cached_map_limit(4, 1u << 20) == 8192, "limit speculative grouping");
    require(!schedule::tree_stream_threshold(k, 4, 0), "unknown last-level cache");
    require(schedule::tree_stream_threshold(k, 8, 24u << 20) == 3145728, "two f64 streams");
    require(schedule::tree_stream_threshold(k, 4, 24u << 20) == 6291456, "two f32 streams");
    k.broadcast = true;
    require(!schedule::prefer_aligned_packs(k), "scalar coefficient has no vector alignment");
    require(schedule::tree_stream_threshold(k, 4, 24u << 20) == 12582912, "one f32 stream");
    k.broadcast = false;
    k.nodes.back() = {Op::root, 2};
    require(!schedule::prefer_aligned_packs(k), "compute-heavy map");
    k.nodes.back() = {Op::mul, 2, 2};
    k.algorithm = Algorithm::sum;
    require(!schedule::prefer_aligned_packs(k), "reduction map has no output stream");
    auto v = schedule::axis(16, 4, 0);
    require(v.columns == 32 && v.elements == 32768, "axis schedule without cache data");
    require(schedule::axis(16, 4, 1280u << 10, true).elements == 163840, "in-cache column sum");
    require(schedule::axis(1, 4, 1280u << 10, true).elements == 32768, "scalar locality");
    auto narrow = schedule::axis(4, 8, 256u << 10);
    require(narrow.columns == 8 && narrow.elements == 8192, "axis schedule small L2");
    require(schedule::axis(8, 4, 4u << 20).elements == 32768, "axis schedule upper bound");
}
void register_lifetimes() {
    // Look up each operand in the actual locations chosen by the
    // scheduler. A reordered shared node must survive every use.
    unsigned scheduled = 0;
    auto check = [&](const Kernel& graph, bool vex) {
        const auto plan = schedule::floats(graph, vex, false);
        require(plan.order.size() == graph.nodes.size(), "incomplete schedule");
        std::vector<unsigned> resident(4 + plan.spills, UINT_MAX);
        std::vector<bool> emitted(graph.nodes.size());
        for (auto id : plan.order) {
            require(!emitted.at(id), "duplicate term");
            const auto& t = graph.nodes[id];
            auto read = [&](unsigned arg) {
                require(emitted.at(arg), "missing operand");
                auto loc = plan.locations[arg];
                if (!loc.memory)
                    require(resident.at(loc.id) == arg, "premature register reuse");
                else
                    require(vex && arg == t.b && graph.nodes[arg].op <= Op::literal, "invalid memory source");
            };
            if (arity(t.op))
                read(t.a);
            if (arity(t.op) >= 2)
                read(t.b);
            if (arity(t.op) == 3)
                read(t.c);
            const auto dest = plan.locations[id];
            if (!vex && arity(t.op) == 2 && t.a != t.b)
                require(dest.id != plan.locations[t.b].id, "SSE destination overwrites right input");
            if (!dest.memory)
                resident.at(dest.id) = id;
            emitted[id] = true;
        }
        require(resident.at(plan.locations[graph.result].id) == graph.result, "missing final result");
        if (plan.saved_spills)
            ++scheduled;
    };
    std::mt19937 random(662);
    for (bool vex : {true, false})
        for (unsigned trial = 0; trial < 1024; ++trial) {
            Kernel graph;
            graph.nodes = {{Op::left}, {Op::right}};
            auto append = [&](Term t) {
                graph.nodes.push_back(t);
                return static_cast<unsigned>(graph.nodes.size() - 1);
            };
            std::vector<unsigned> live;
            for (unsigned i = 0; i < 5 + trial % 23; ++i) {
                auto a = append({Op::literal, 0, 0, i + 1});
                live.push_back(append({Op::add, a, i % 2}));
            }
            while (live.size() > 1) {
                unsigned k = random() % static_cast<unsigned>(live.size() - 1);
                auto x = live.back(), y = live[k];
                live.pop_back();
                if (vex && random() % 3 == 0)
                    live[k] = append({Op::fma, x, y, 0, static_cast<unsigned>(random() % 2)});
                else
                    live[k] = append({Op::sub, x, y});
                if (random() % 3 == 0)
                    live[k] = append({Op::mul, live[k], x});
            }
            graph.result = live.front();
            check(graph, vex);
        }
    require(scheduled > 1800, "missed opportunities to shorten live ranges");
}

void indexed_captures() {
    Program p;
    auto& create = p.functions.emplace_back();
    create.symbol = "make";
    create.values = 6;
    create.visible = true;
    const auto first = (uint64_t{2} << 32) + 1;
    create.code.push_back({Action::call,
                           4,
                           "hp_slot",
                           {Arg{}, Arg::value(2), Arg::str("a"), Arg::str("make"), Arg::imm(first)}});
    create.code.push_back(
        {Action::call,
         5,
         "hp_slot",
         {Arg::value(4), Arg::value(3), Arg::str("b"), Arg::str("make"), Arg::imm(first + 1)}});
    create.code.push_back(
        {Action::call, 6, "hp_function", {Arg::addr("read"), Arg::value(5), Arg{}, Arg::str("make")}});
    create.code.push_back({Action::finish, 0, {}, {Arg::value(6)}});
    auto& read = p.functions.emplace_back();
    read.symbol = "read";
    read.values = 4;
    read.code.push_back({Action::call,
                         4,
                         "hp_capture",
                         {Arg::value(1), Arg::imm(first + 1), Arg::str("b"), Arg::str("use")}});
    read.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code, wrong.functions[1].code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid closure layout was accepted");
    };
    reject([](auto& c, auto&) { c[1].args[4].bits--; });
    reject([](auto& c, auto&) { c[1].args[0] = Arg{}; });
    reject([](auto& c, auto&) { c[1].args[1] = Arg::value(4); });
    reject([](auto& c, auto&) { c[3].args[0] = Arg::value(5); });
    reject([](auto&, auto& r) { r[0].args[1].bits++; });
    reject([](auto&, auto& r) { r[0].args[1] = Arg{}; });
    reject([](auto&, auto& r) { r[0].args[2] = Arg::str("a"); });
    reject([](auto&, auto& r) { r[1].args[0] = Arg::value(1); });
}

void binary_layouts() {
    Program p;
    auto& k = p.kernels.emplace_back();
    k.type = Element::u8;
    k.symbol = "swap";
    k.algorithm = Algorithm::swap_bytes;
    k.monad = true;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "fields";
    fn.values = 4;
    fn.code.push_back(
        {Action::call, 4, "hp_pack_swap", {Arg{}, Arg::value(3), Arg::addr(k.symbol), Arg::str("pack")}});
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.kernels[0], wrong.functions[0].code[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid byte layout was accepted");
    };
    reject([](auto& kernel, auto&) { kernel.monad = false; });
    reject([](auto& kernel, auto&) { kernel.visible = true; });
    reject([](auto& kernel, auto&) { kernel.type = Element::i32; });
    reject([](auto& kernel, auto&) { kernel.nodes.push_back({Op::right}); });
    reject([](auto& kernel, auto&) {
        kernel.algorithm = Algorithm::matches;
        kernel.monad = false;
    });
    reject([](auto&, auto& op) { op.args[2] = Arg{}; });
    reject([](auto&, auto& op) { op.target = "hp_decode_swap"; });
    reject([](auto&, auto& op) { op.target = "hp_specialize"; });
    fn.code.front() = {
        Action::call,
        4,
        "hp_decode_little",
        {Arg::value(2), Arg::value(3), Arg::value(1), Arg::str(std::string("reverse") + '\0' + "decode")}};
    verify(p);
    reject([](auto&, auto& op) { op.args[2] = Arg{}; });
    reject([](auto&, auto& op) { op.args[3] = Arg::str("one"); });
    reject([](auto&, auto& op) { op.args[3].text += '\0'; });
    reject([](auto&, auto& op) { op.args[3].text.insert(0, 1, '\0'); });
}

void bit_preimages() {
    using namespace x64::value_code;
    // The test oracle applies the operations in source order. The
    // transform sees them in reverse, as it would walking from a use.
    std::mt19937 random(317);
    for (unsigned n = 0; n < 2048; ++n) {
        struct Operation {
            ByteLogic op;
            uint8_t argument;
        };
        std::vector<Operation> operations;
        for (unsigned j = 0; j < 1 + n % 8; ++j)
            operations.push_back({static_cast<ByteLogic>(1 + random() % 3), static_cast<uint8_t>(random())});
        ByteTransform bits;
        for (auto i = operations.rbegin(); i != operations.rend(); ++i)
            bits.prepend(i->op, i->argument);
        ByteSet predicate;
        for (unsigned x = 0; x < 256; ++x)
            predicate[x] = (random() & 1) != 0;
        const auto result = bits.preimage(predicate);
        for (unsigned x = 0; x < 256; ++x) {
            unsigned y = x;
            for (const auto op : operations) {
                switch (op.op) {
                case ByteLogic::intersect:
                    y &= op.argument;
                    break;
                case ByteLogic::unite:
                    y |= op.argument;
                    break;
                case ByteLogic::toggle:
                    y ^= op.argument;
                    break;
                case ByteLogic::none:
                    break;
                }
            }
            require(((x & bits.keep) ^ bits.flip) == y && result[x] == predicate[y],
                    "byte predicate preimage");
        }
    }
}

void integer_intervals() {
    using namespace x64::value_code;
    using namespace rt::transient;
    using M = x64::value_code::Step::Mode;
    struct Relation {
        const char* name;
        bool operator()(int a, int b) const {
            auto op = std::string_view(name);
            return op == "lt" ? a < b : op == "le" ? a <= b : op == "ge" ? a >= b : a > b;
        }
    };
    constexpr Relation orders[]{{"lt"}, {"le"}, {"gt"}, {"ge"}};
    const std::array<size_t, 7> definitions{3, 3, 3, 3, 0, 1, 2};
    const std::array<size_t, 3> regions{};
    const std::array<unsigned, 7> uses{0, 0, 0, 2, 1, 1, 0};
    auto try_group = [&](Steps input, unsigned probe = 0) {
        auto partitions = regions;
        auto readers = uses;
        if (probe == 1)
            readers[4] = 2;
        if (probe == 2)
            partitions[0] = 1;
        if (probe == 3)
            input[1].args[0] = Arg::value(2);
        if (probe == 4) {
            input.insert(input.begin() + 2, x64::value_code::Step("length", Instruction{}));
            const std::array<size_t, 4> extra{};
            group_intervals(input, definitions, extra, readers);
        } else
            group_intervals(input, definitions, partitions, readers);
        return input;
    };
    auto compare = [](Relation order, Word limit, bool reverse) {
        auto x = Arg::value(3), y = Arg::imm(limit);
        if (reverse)
            std::swap(x, y);
        return x64::value_code::Step(order.name, Instruction{Action::call, 0, "", {x, y}});
    };
    auto combine = [](bool outside) {
        return x64::value_code::Step(outside ? "or" : "and",
                                     Instruction{Action::call, 0, "", {Arg::value(4), Arg::value(5)}});
    };
    // Exercise every comparison polarity, both input orders, and
    // disjunction as well as intersection on both sides of zero.
    size_t accepted = 0;
    for (auto a : orders)
        for (auto b : orders)
            for (unsigned config = 0; config < 8; ++config)
                for (int lo = -2; lo <= 2; ++lo)
                    for (int hi = -2; hi <= 2; ++hi) {
                        auto input =
                            try_group({compare(a, number_word(lo), config & 1),
                                       compare(b, number_word(hi), config & 2), combine(config & 4)});
                        auto& step = input.back();
                        if (step.guarded.kind != Guarded::interval)
                            continue;
                        ++accepted;
                        require(input[0].mode == M::skip && input[1].mode == M::skip &&
                                    step.args[0].id() == 3 &&
                                    step.guarded.condition == ((config & 4) ? 0x87 : 0x86),
                                "wrong interval operands or branch");
                        const auto start = step.args[1].bits, end = step.args[2].bits;
                        for (int x = -4; x <= 4; ++x) {
                            const bool left = config & 1 ? a(lo, x) : a(x, lo);
                            const bool right = config & 2 ? b(hi, x) : b(x, hi);
                            const bool expected = config & 4 ? left || right : left && right;
                            const bool inside = number_word(x) - start <= end - start;
                            require((inside != (step.helper == "hp_local_outside")) == expected,
                                    "incorrect interval");
                        }
                    }
    require(accepted == 16 * (15 + 10 + 10 + 6), "missed integer intervals");
    auto sample = [&](Word a, Word b) {
        return Steps{compare({"ge"}, a, false), compare({"le"}, b, false), combine(false)};
    };
    for (unsigned probe = 1; probe <= 4; ++probe)
        require(try_group(sample(number_word(-4), number_word(2)), probe).back().guarded.kind ==
                    Guarded::none,
                "interval crossed a use, label, input or instruction");
    for (auto input : {sample(number_word(1), fixed_word(5)), sample(index_word(1), wide_word(5)),
                       sample(byte_word(1), byte_word(5)), sample(number_word(5), number_word(4))})
        require(try_group(input).back().guarded.kind == Guarded::none, "incompatible interval endpoints");
    constexpr auto top = int64_t{1} << 60;
    for (auto input :
         {sample(number_word(-top), number_word(top - 1)), sample(fixed_word(-top), fixed_word(top - 1)),
          sample(index_word(0), index_word(UINT32_MAX)), sample(wide_word(0), wide_word(top - 1))})
        require(try_group(input).back().guarded.kind == Guarded::interval,
                "failed to close a full-width interval");

    // Two counts of the same input are interchangeable here. All
    // other operand, sign and control-flow variations must stay intact.
    constexpr std::array<size_t, 9> defs{5, 5, 5, 5, 0, 1, 2, 3, 4};
    auto query = [](const char* op, unsigned id) {
        return x64::value_code::Step(op, Instruction{Action::call, 0, "", {Arg{}, Arg::value(id)}});
    };
    for (auto op : {"length", "field_count", "shape_rank", "axis_count", "utf8_length"})
        for (unsigned config = 0; config < 8; ++config)
            for (unsigned probe = 0; probe < 9; ++probe) {
                bool outside = config & 1;
                auto reads = std::array<unsigned, 9>{0, 0, 0, 2, 1, 1, 1, 1, 0};
                std::array<size_t, 5> labels{};
                auto zero = Arg::imm(probe == 1 ? number_word(1) : number_word(0));
                auto limit = Arg::imm(number_word(11));
                auto low = Arg::value(4), high = Arg::value(6);
                if (config & 2)
                    std::swap(zero, low);
                if (config & 4)
                    std::swap(limit, high);
                bool accept_zero = outside != (probe == 2);
                bool greater = outside != bool(config & 4);
                auto test = [&](const char* name, Arg a, Arg b) {
                    return x64::value_code::Step(name, Instruction{Action::call, 0, "", {a, b}});
                };
                Steps chain{query(probe == 3 ? "type" : op, 3), test(accept_zero ? "equal" : "ne", low, zero),
                            query(probe == 4 ? "type" : op, probe == 5 ? 2 : 3),
                            test(greater ? (outside ? "gt" : "ge") : (outside ? "lt" : "le"), high, limit),
                            test(outside ? "or" : "and", Arg::value(5), Arg::value(7))};
                if (probe == 6)
                    reads[6] = 2;
                if (probe == 7)
                    labels[0] = 1;
                if (probe == 8)
                    labels[2] = 1;
                group_intervals(chain, defs, labels, reads);
                if (probe == 0) {
                    auto& result = chain.back();
                    require(result.guarded.kind == Guarded::interval && result.args[0].id() == 4 &&
                                result.args[1].bits == number_word(1) &&
                                result.args[2].bits == number_word(11) &&
                                result.guarded.condition == (outside ? 0x87 : 0x86) &&
                                chain[0].mode == M::invoke && chain[1].mode == M::skip &&
                                chain[2].mode == M::skip && chain[3].mode == M::skip,
                            "failed to recognize a count interval");
                } else {
                    require(chain.back().guarded.kind == Guarded::none && chain[2].mode == M::invoke &&
                                chain[1].mode == M::invoke && chain[3].mode == M::invoke,
                            "unjustified count interval");
                }
            }
}

void record_call_groups() {
    using namespace x64::value_code;
    using S = x64::value_code::Step;
    using M = S::Mode;
    Program program;
    ByteClasses classes(program);
    enum Change {
        closed,
        captured,
        unresolved,
        request,
        io,
        branch,
        shared,
        duplicate,
        native_case,
        declined,
        outer,
        checkpoint,
        large,
        paired
    };
    for (auto count : {4u, 5u, 7u, 16u, 32u, 33u})
        for (auto change : {closed, captured, unresolved, request, io, branch, shared, duplicate, native_case,
                            declined, outer, checkpoint, large, paired}) {
            Function fn;
            Steps steps;
            auto emit = [&](std::string name, std::string target, Arg a = {}, Arg b = {}, Arg c = {}) {
                auto id = ++fn.values;
                fn.code.push_back({Action::call, id, std::move(target), {a, b, c}});
                steps.emplace_back(name, fn.code.back());
                return id;
            };
            if (change == large)
                fn.values = 254;
            Arg prefix = change == outer ? Arg::value(2) : Arg{};
            std::vector<size_t> builders;
            std::map<std::string, Id> values;
            for (unsigned k = 0; k < count; ++k) {
                if (change == branch && k == 2) {
                    fn.code.push_back({Action::label, 0, "later", {}});
                    steps.emplace_back(M::skip, fn.code.back());
                }
                if (change == shared && k == 2)
                    emit("length", "hp_length", {}, prefix);
                const auto op = change == request ? "hp_call_now" : change == io ? "hp_io_now" : "hp_call";
                auto id = emit("known", op, Arg::value(1), {}, Arg::value(3));
                auto& call = steps.back();
                call.entry = change == captured ? S::Entry::captured : S::Entry::closed;
                if (change == unresolved)
                    call.entry = S::Entry::dispatch;
                if (change == declined)
                    call.mode = M::decline;
                if (change == checkpoint) {
                    call.continuation.emplace();
                    call.continuation->inputs.resize(CheckpointMask::header);
                }
                if (change == paired)
                    call.helper = "hp_local_byte_pair";
                if (change == native_case) {
                    call.helper = "hp_local_native";
                }
                auto key = "k" + std::to_string(change == duplicate ? 0 : count - k);
                values.emplace(key, id);
                builders.push_back(steps.size());
                prefix = Arg::value(
                    emit("with", k ? "hp_append_field" : "hp_with", prefix, Arg::value(id), Arg::str(key)));
            }
            emit("record", "hp_record", prefix);
            group_values(fn, steps, classes);
            const bool expected = count >= 5 && count <= 32 && (change == closed || change == captured);
            require((steps.back().helper == "hp_local_fields") == expected, "record grouping across calls");
            for (auto index : builders)
                require((steps[index].mode == M::skip) == expected, "a partial record was consumed");
            if (!expected)
                continue;
            std::string slots, keys;
            for (const auto& [key, id] : values) {
                slots.push_back(static_cast<char>(id));
                keys.push_back(static_cast<char>(key.size()));
                keys += key;
            }
            require(steps.back().args[1].text == slots + keys && steps.back().args[2].bits == count,
                    "lost key or slot");
        }
}

void bounded_part_offsets() {
    using namespace x64::value_code;
    using namespace rt::transient;
    using S = x64::value_code::Step;
    using M = S::Mode;
    Program program;
    ByteClasses classes(program);
    constexpr auto safe = UINT32_MAX - (ByteReduction::input_limit - 1);
    enum Change {
        plain,
        swapped,
        boundary,
        overflow,
        negative,
        wrong_type,
        shared,
        untyped,
        barrier,
        missing_type,
        non_positions,
        guarded_origin,
        callback,
        native_origin,
        checkpoint
    };
    for (auto change : {plain, swapped, boundary, overflow, negative, wrong_type, shared, untyped, barrier,
                        missing_type, non_positions, guarded_origin, callback, native_origin, checkpoint})
        for (unsigned flags = 0; flags < 4; ++flags) {
            Function fn;
            fn.values = 12;
            Steps steps;
            auto add = [&](Id id, const char* op, Arg a = {}, Arg b = {}, Arg c = {}) -> S& {
                fn.code.push_back({Action::call, id, std::string("hp_") + op, {a, b, c}});
                steps.emplace_back(op, fn.code.back());
                return steps.back();
            };
            auto& query = add(4, change == untyped ? "byte_query" : "byte_positions", Arg::value(1),
                              Arg::value(2), Arg::addr("predicate"));
            const ByteQuery descriptor{BytePredicate::equal,
                                       change == non_positions ? ByteUse::count : ByteUse::positions, false,
                                       false};
            query.args[4] = Arg::imm(descriptor.encode());
            if (change != untyped && change != missing_type)
                query.args[5] = Arg::value(3);
            if (change == guarded_origin) {
                add(11, "length", {}, Arg::value(4));
                fn.code.push_back({Action::jump_unless, 0, "later", {Arg::value(11)}});
                steps.emplace_back(M::branch, fn.code.back());
                fn.code.push_back({Action::finish, 0, "", {Arg::value(4)}});
                steps.emplace_back(M::skip, fn.code.back());
                fn.code.push_back({Action::label, 0, "later", {}});
                steps.emplace_back(M::skip, fn.code.back());
            } else if (change == callback || change == native_origin || change == checkpoint) {
                auto& op = add(11,
                               change == callback        ? "call"
                               : change == native_origin ? "native"
                                                         : "length",
                               {}, Arg::value(2));
                if (change == checkpoint) {
                    op.continuation.emplace();
                    op.continuation->inputs.resize(CheckpointMask::header);
                }
            }
            auto amount = change == boundary ? safe : change == overflow ? safe + 1 : 1;
            add(5, "literal") = S(change == wrong_type ? number_word(amount) : index_word(amount));
            auto a = Arg::value(4), b = Arg::value(5);
            if (change == swapped)
                std::swap(a, b);
            const auto at = steps.size();
            add(6, change == negative ? "sub" : "add", a, b);
            if (change == barrier) {
                fn.code.push_back({Action::label, 0, "later", {}});
                steps.emplace_back(M::skip, fn.code.back());
            }
            add(7, "length", {}, Arg::value(2));
            auto lo = Arg::value(6), hi = Arg::value(3);
            if (flags & 1)
                std::swap(lo, hi);
            add(8, "fields_2", lo, hi, Arg::str("\005start\004stop"));
            const auto cut = steps.size();
            add(9, flags & 2 ? "segment_text" : "cut", Arg::value(8), Arg::value(2));
            if (change == shared)
                add(10, "length", {}, Arg::value(6));
            group_values(fn, steps, classes);
            const bool fold =
                (change == plain || change == swapped || change == boundary || change == guarded_origin);
            const auto& parts = steps[cut];
            require(parts.helper == (flags & 2 ? "hp_local_text_parts" : "hp_local_parts") &&
                        parts.args[flags & 1].id() == (fold ? 4u : 6u) &&
                        parts.args[1 - (flags & 1)].id() == 3 && parts.args[4].kind == Arg::Kind::immediate &&
                        parts.args[5].kind == Arg::Kind::immediate &&
                        parts.args[4 + (flags & 1)].bits == (fold ? amount : 0) &&
                        parts.args[5 - (flags & 1)].bits == 0 && (steps[at].mode == M::skip) == fold,
                    "misplaced checked offset across another operation");
        }
}

void selected_maps() {
    using namespace x64::value_code;
    using S = x64::value_code::Step;
    using M = S::Mode;
    Program program;
    ByteClasses classes(program);
    enum Change { plain, clipped, dropped, alias, shared, named, dyad, dynamic, intervening, branch };
    for (auto change : {plain, clipped, dropped, alias, shared, named, dyad, dynamic, intervening, branch}) {
        Function fn;
        fn.values = 10;
        Steps steps;
        auto add = [&](Id id, const char* op, Arg a = {}, Arg b = {}, Arg c = {}) {
            fn.code.push_back({Action::call, id, std::string("hp_") + op, {a, b, c}});
            steps.emplace_back(op, fn.code.back());
        };
        add(4, "where", {}, Arg::value(2));
        Id positions = change == dynamic ? 2 : 4;
        if (change == clipped || change == dropped) {
            add(5, change == clipped ? "take" : "drop", Arg::value(1), Arg::value(4));
            positions = 5;
        }
        const auto select = steps.size();
        add(6, "select", Arg::value(3), Arg::value(positions), Arg::str(change == named ? "row" : ""));
        if (change == alias) {
            add(7, "retire", Arg::value(6), Arg::value(3), Arg::value(positions));
            steps.back().mode = M::alias;
        }
        if (change == intervening)
            add(8, "length", {}, Arg::value(3));
        if (change == branch) {
            fn.code.push_back({Action::label, 0, "later", {}});
            steps.emplace_back(M::skip, fn.code.back());
        }
        const auto map = steps.size();
        add(9, "each", change == dyad ? Arg::value(2) : Arg{}, Arg::value(change == alias ? 7 : 6),
            Arg::value(1));
        if (change == shared)
            add(10, "length", {}, Arg::value(6));
        group_values(fn, steps, classes);
        const auto& result = steps[map];
        if (change == plain || change == clipped || change == dropped || change == alias) {
            require(steps[select].mode == M::skip && result.helper == "hp_local_selected_each" &&
                        result.args[0].id() == 3 && result.args[1].id() == positions &&
                        result.args[2].id() == 1,
                    "positional map lost its source, positions or method");
        } else
            require(steps[select].helper == "hp_local_select" && result.helper == "hp_local_each",
                    "map absorbed a shared, labelled or unordered selector");
    }
}
void byte_slices() {
    using namespace x64::value_code;
    using namespace rt::transient;
    using S = x64::value_code::Step;
    using M = S::Mode;
    for (int n = 1; n <= 16; ++n)
        for (unsigned flags = 0; flags < 16; ++flags) {
            const auto match = ByteMatch::read(flags);
            Function fn;
            fn.values = 11;
            Steps steps;
            auto add = [&](Id id, std::string name, Arg left, Arg right) -> S& {
                fn.code.push_back({Action::call, id, "hp_" + name, {left, right}});
                return steps.emplace_back(name, fn.code.back());
            };
            auto bytes = Arg::value(3);
            if (match.text) {
                add(4, "pack_bytes", {}, bytes);
                bytes = Arg::value(4);
            }
            auto literal = Arg::addr("$literal");
            literal.bits = object_tag;
            auto& key = add(5, "literal", literal, {});
            key.mode = M::alias;
            key.helper.clear();
            auto count = Arg::imm(number_word(match.suffix ? -n : n));
            if (match.clamped) {
                add(6, "length", {}, bytes);
                auto length = Arg::value(6), limit = Arg::imm(number_word(n));
                if (n & 1)
                    std::swap(length, limit);
                add(7, "min", length, limit);
                count = Arg::value(7);
                if (match.suffix) {
                    add(8, "neg", {}, count);
                    count = Arg::value(8);
                }
            }
            add(9, "take", count, bytes);
            auto& test = add(10, match.different ? "different" : "same", Arg::value(9), Arg::value(5));
            test.guarded = {Guarded::spelling, static_cast<uint8_t>(n), static_cast<uint8_t>(Layout::bytes),
                            static_cast<uint8_t>(match.different ? 0x95 : 0x94)};
            auto original = steps;
            require(match_byte_slices(fn, steps) == 1 && test.guarded.kind == Guarded::byte_slice &&
                        test.args[0].id() == 3 && test.args[2].bits == flags &&
                        test.guarded.tag == static_cast<uint8_t>(match.text ? Layout::text : Layout::bytes),
                    "incorrect byte slice lowering");

            auto reject = [&](auto change) {
                auto altered = fn;
                auto work = original;
                change(altered, work);
                require(!match_byte_slices(altered, work), "unsound byte slice lowering");
            };
            reject([](auto&, auto& work) { work.back().guarded.tag = static_cast<uint8_t>(Layout::text); });
            reject([](auto&, auto& work) { work.back().guarded.operand = 0; });
            reject([](auto&, auto& work) { work.back().guarded.operand = 17; });
            reject([](auto&, auto& work) { work[work.size() - 2].args[0] = Arg::imm(number_word(18)); });
            reject([](auto& body, auto& work) {
                body.code.push_back({Action::call, 11, "hp_length", {Arg{}, Arg::value(9)}});
                work.emplace_back("length", body.code.back());
            });
            reject([](auto& body, auto& work) {
                body.code.insert(body.code.end() - 1, Instruction{Action::label, 0, "$another", {}});
                work.insert(work.end() - 1, S(M::branch, body.code[body.code.size() - 2]));
            });
            auto retired = [](auto& body, auto& work) {
                auto i = body.code.size() - 1;
                body.code.insert(body.code.end() - 1,
                                 Instruction{Action::call, 11, "hp_retire", {Arg::value(9)}});
                work.insert(work.end() - 1, S(M::alias, body.code[i]));
            };
            reject([&](auto& body, auto& work) {
                retired(body, work);
                body.code.push_back({Action::finish, 0, {}, {Arg::value(11)}});
                work.emplace_back(M::branch, body.code.back());
            });
            retired(fn, original);
            require(match_byte_slices(fn, original) == 1, "dead retirement hid a private byte slice");
            if (match.clamped)
                reject([](auto&, auto& work) {
                    for (auto& step : work)
                        if (step.helper == "hp_local_length")
                            step.args[1] = Arg::value(2);
                });
        }
}

void node_views() {
    using namespace x64::value_code;
    using S = x64::value_code::Step;
    using V = Guarded::View;
    using rt::transient::Layout;
    ViewFacts views(32);
    auto producer = [&](unsigned id, std::string name, S::Mode mode = S::Mode::invoke,
                        S::Entry entry = S::Entry::dispatch) {
        S step;
        step.mode = mode;
        step.entry = entry;
        step.helper = std::move(name);
        views.define(id, step);
    };
    producer(4, "hp_local_split_text");
    producer(5, "hp_local_split_ascii");
    producer(6, "hp_local_field_names");
    producer(7, "hp_local_pack_bytes");
    producer(8, "hp_local_encoded_spans", S::Mode::gather);
    producer(9, "hp_local_decode");
    producer(10, "hp_local_split_item");
    producer(11, "hp_local_replace_text");
    producer(12, "hp_local_roundtrip");
    producer(13, "hp_local_spans", S::Mode::gather);
    producer(14, "hp_local_split_text", S::Mode::join);
    producer(15, "hp_local_split_text", S::Mode::invoke, S::Entry::captured);
    producer(17, "hp_local_mapped_stream");
    producer(18, "hp_local_byte_stream");
    producer(19, "hp_local_byte_select");
    producer(20, "hp_local_mapped_stream", S::Mode::invoke, S::Entry::captured);
    producer(21, "hp_local_byte_stream", S::Mode::join);
    S relayed;
    relayed.mode = S::Mode::invoke;
    relayed.guarded.kind = Guarded::mapped_stream;
    relayed.helper = "hp_local_mapped_stream";
    relayed.args[1] = Arg::value(7);
    views.define(22, relayed);
    require(relayed.guarded.view == V::bytes, "lost exact descriptor at a mapped predicate");
    S alias;
    alias.mode = S::Mode::alias;
    alias.args[0] = Arg::value(4);
    views.define(16, alias);
    auto check = [&](unsigned id, Guarded::Kind kind, V expected, Layout layout = Layout::text) {
        S step;
        step.mode = S::Mode::invoke;
        step.guarded = {kind, 0, static_cast<uint8_t>(layout)};
        const auto operand = kind == Guarded::size || kind == Guarded::empty || kind == Guarded::rank ||
                             kind == Guarded::utf8_length || kind == Guarded::digit_query;
        step.args[operand ? 1 : 0] = Arg::value(id);
        views.define(id == 24 ? 25 : 24, step);
        require(step.guarded.view == expected, "incorrect compact input layout");
    };
    for (unsigned id = 1; id <= 16; ++id) {
        const auto value = id == 4 || id == 5 || id == 16 ? V::pieces
                           : id == 6                      ? V::words
                           : id == 7 || id == 8           ? V::bytes
                           : id == 9 || id == 10          ? V::text
                                                          : V::unknown;
        auto vector = value == V::text ? V::unknown : value;
        for (auto kind : {Guarded::size, Guarded::empty, Guarded::rank, Guarded::element})
            check(id, kind, vector);
        // Only a successful ordinal into a list of texts proves a
        // text descriptor. A byte is immediate, not another view.
        check(24, Guarded::spelling, value == V::words || value == V::pieces ? V::text : V::unknown);
        check(id, Guarded::utf8_length, value == V::text ? V::text : V::unknown);
        check(id, Guarded::choices, value == V::text ? V::text : V::unknown);
        for (auto kind : {Guarded::spelling, Guarded::byte_slice}) {
            check(id, kind, value == V::text ? V::text : V::unknown);
            check(id, kind, value == V::bytes ? V::bytes : V::unknown, Layout::bytes);
        }
        check(id, Guarded::field, V::unknown);
    }
    for (unsigned id = 1; id <= 22; ++id) {
        const auto expected = id == 7 || id == 8 || id == 19 || id == 22 ? V::bytes
                              : id == 17 || id == 18                     ? V::byte_span
                                                                         : V::unknown;
        for (auto kind : {Guarded::digit_query, Guarded::digits})
            check(id, kind, expected);
        if (expected == V::byte_span) {
            check(id, Guarded::element, V::unknown);
            check(id, Guarded::empty, V::unknown);
            check(id, Guarded::spelling, V::unknown, Layout::bytes);
        }
    }
}

void choice_tables() {
    using namespace x64::value_code;
    using namespace rt::transient;
    x64::value_code::Step step;
    auto encode = [](std::string_view word) {
        auto code = field_code(word);
        std::string packed(reinterpret_cast<const char*>(&code), sizeof(code));
        if (code & full_name)
            packed += word;
        return packed;
    };
    for (unsigned n = 0; n <= 17; ++n)
        for (unsigned count = 1; count <= 9; ++count) {
            std::string bytes;
            for (unsigned i = 0; i < count; ++i)
                bytes += encode(std::string(n, static_cast<char>(i)));
            auto check = [&](bool ok) {
                require(short_choices(step) == ok, "incorrect short membership table bounds");
            };
            step.args = {Arg::value(3), Arg::str(bytes), Arg::imm(count)};
            check(n <= 16 && count <= 8);
            step.args[2] = Arg::imm(0);
            check(false);
            step.args[2] = Arg::imm(count);
            step.args[1].text.push_back('X');
            check(false);
            step.args[1].text.resize(bytes.size() - 1);
            check(false);
        }
    auto malformed = encode("ABC");
    malformed[4] = 'x';
    step.args = {Arg::value(3), Arg::str(malformed), Arg::imm(1)};
    require(!short_choices(step), "unused bytes are part of a field code");
}

void extent_branches() {
    using namespace x64::value_code;
    using M = x64::value_code::Step::Mode;
    using A = Action;
    // The branch selects its own polarity. The producer only describes
    // the comparison and any negations that no longer need a value.
    for (auto transfer : {A::jump_if, A::jump_unless, A::exit_if, A::exit_unless})
        for (unsigned invert : {0u, 1u})
            for (unsigned negations = 0; negations <= 3; ++negations)
                for (unsigned reject = 0; reject <= 4; ++reject) {
                    Function fn;
                    fn.values = 4 + negations;
                    Steps steps;
                    std::vector<size_t> last(fn.values + 1);
                    std::vector<bool> saved(fn.values + 1);
                    fn.code.push_back(
                        {A::call, 4, "hp_empty_guard", {Arg{}, Arg::value(3), Arg::imm(invert)}});
                    steps.emplace_back("empty_guard", fn.code.back()).guarded = {Guarded::empty};
                    Id id = 4;
                    for (unsigned j = 0; j < negations; ++j) {
                        last[id] = steps.size();
                        fn.code.push_back({A::call, id + 1, "hp_not", {Arg{}, Arg::value(id)}});
                        auto& op = steps.emplace_back("not", fn.code.back());
                        op.mode = M::scalar;
                        ++id;
                    }
                    saved[reject == 1 ? 4 : 0] = true;
                    if (reject == 2) {
                        fn.code.push_back({A::call, 0, "hp_guard", {Arg::value(id)}});
                        steps.emplace_back("guard", fn.code.back());
                    }
                    last[id] = steps.size();
                    fn.code.push_back({transfer,
                                       0,
                                       {},
                                       {Arg::value(reject == 3 ? 3 : id), Arg::value(reject == 4 ? id : 3)}});
                    steps.emplace_back(M::branch, fn.code.back());
                    const bool applied = test_only(fn, steps, 0, last, saved);
                    require(applied == !reject, "extent branch reachability");
                    require(steps.front().test_only == applied, "extent flag value");
                    if (applied) {
                        require(steps.front().condition == (0x84 ^ invert), "extent flag condition");
                        require(steps.back().condition == (0x84 ^ invert ^ (negations & 1)),
                                "extent branch condition");
                    } else
                        require(!steps.back().condition, "unchanged branch");
                }
}

void spelling_branches() {
    using namespace x64::value_code;
    using namespace rt::transient;
    using S = x64::value_code::Step;
    using M = S::Mode;
    using A = Action;
    // A hit falls through an ordinary jump but takes an exit. The
    // complement operations and negated guards must agree on both.
    auto sample = [](A action, uint8_t cc, bool different) {
        Function fn;
        fn.values = 6;
        Steps steps;
        for (auto k : {0, 1}) {
            auto address = Arg::addr(k ? "$two" : "$one");
            address.bits = object_tag;
            const auto code = static_cast<Id>(4 + k);
            auto condition = static_cast<uint8_t>(different ? 0x85 : 0x84);
            auto target = different ? "different" : "same";
            auto tag = static_cast<uint8_t>(Layout::text);
            fn.code.push_back({A::call, code, "hp_same", {Arg::value(3), address}});
            auto& op = steps.emplace_back(target, fn.code.back());
            op.guarded = {Guarded::spelling, 3, tag, static_cast<uint8_t>(condition + 16)};
            op.condition = condition;
            op.test_only = true;
            const auto label = k ? "$miss" : "$second";
            const bool jump = action == A::jump_if || action == A::jump_unless;
            fn.code.push_back({action, 0, jump ? label : "", {Arg::value(code), Arg::imm(nothing)}});
            steps.emplace_back(M::branch, fn.code.back()).condition = cc;
            if (jump) {
                fn.code.push_back({A::finish, 0, {}, {Arg::imm(nothing)}});
                steps.emplace_back(M::branch, fn.code.back());
                fn.code.push_back({A::label, 0, label, {}});
                steps.emplace_back(M::branch, fn.code.back());
            }
        }
        fn.code.push_back({A::finish, 0, {}, {Arg::imm(nothing)}});
        steps.emplace_back(M::branch, fn.code.back());
        return std::pair{fn, steps};
    };
    for (auto action : {A::jump_if, A::jump_unless, A::exit_if, A::exit_unless}) {
        for (auto cc : {0x84, 0x85}) {
            for (auto different : {false, true}) {
                auto [fn, steps] = sample(action, static_cast<uint8_t>(cc), different);
                auto cases = spelling_cases(fn, steps);
                const bool accepts = (action == A::jump_unless || action == A::exit_if) == (cc == 0x84);
                require(accepts ? cases.size() == 2 && cases[0].count == 2 && cases[1].count == 0
                                : cases.empty(),
                        "spelling choice lost the condition polarity");
            }
        }
    }
    auto [fn, steps] = sample(A::jump_unless, 0x84, false);
    auto reject = [&](auto change) {
        auto body = fn;
        auto work = steps;
        change(body, work);
        require(spelling_cases(body, work).empty(), "unsound spelling chain");
    };
    reject([](auto&, auto& s) { s[4].args[0] = Arg::value(2); });
    reject([](auto&, auto& s) { s[0].test_only = false; });
    reject([](auto&, auto& s) { s[4].args[1].bits += sizeof(Node); });
    reject([](auto&, auto& s) { s[4].guarded.tag = static_cast<uint8_t>(Layout::bytes); });
    reject([](auto&, auto& s) { s[4].guarded.operand = 17; });
    reject([](auto&, auto& s) { s[1].condition = 0x85; });
    reject([](auto& f, auto&) { f.code[1].target = "$unresolved"; });
    reject([](auto& f, auto& s) {
        f.code.insert(f.code.begin() + 4, Instruction{A::call, 6, "hp_await", {}});
        s.insert(s.begin() + 4, S("await", f.code[4]));
    });
}

void digit_checks() {
    using namespace x64::value_code;
    using namespace rt::transient;
    using S = x64::value_code::Step;
    using M = S::Mode;
    // Feed the planner an arbitrary complete truth table. Flipping
    // even one unreachable-looking byte must invalidate the proof.
    enum Edge { direct, bypass, rejoin, observe, saved, other };
    auto match = [](ByteFilter filter, Edge edge) {
        Function fn;
        fn.values = 7;
        auto& code = fn.code;
        if (edge == bypass || edge == rejoin)
            code.push_back({Action::jump_if, 0, edge == bypass ? "$valid" : "$other", {Arg::value(2)}});
        const auto first = code.size();
        ByteQuery query{BytePredicate::equal, ByteUse::any, false, false};
        code.push_back(
            {Action::call,
             4,
             "hp_byte_query",
             {Arg::imm(byte_word(0)), Arg::value(3), Arg::addr("predicate"), {}, Arg::imm(query.encode())}});
        code.push_back({Action::call, 5, "hp_guard", {Arg::value(4)}});
        code.push_back({Action::jump_unless, 0, "$valid", {Arg::value(5)}});
        if (edge == rejoin) {
            code.push_back({Action::label, 0, "$other", {}});
            code.push_back({Action::jump_if, 0, "$valid", {Arg::value(2)}});
        }
        if (edge == saved)
            code.push_back({Action::call, 7, "hp_record", {}});
        code.push_back({Action::finish, 0, {}, {edge == observe ? Arg::value(4) : Arg::imm(nothing)}});
        code.push_back({Action::label, 0, "$valid", {}});
        const auto last = code.size();
        code.push_back({Action::call,
                        6,
                        "hp_decode_digits",
                        {Arg::value(edge == other ? 2 : 3), Arg::imm(byte_word(48)), Arg::imm(10)}});
        code.push_back({Action::finish, 0, {}, {Arg::value(6)}});
        Steps steps;
        for (auto& op : code) {
            if (op.action == Action::call)
                steps.emplace_back(op.target.substr(3), op);
            else
                steps.emplace_back(M::branch, op);
            if (op.result == 7) {
                steps.back().mode = M::gather;
                steps.back().args[1] = Arg::str(std::string(1, char(4)));
                steps.back().args[2] = Arg::imm(1);
            }
        }
        steps[first].byte_filter = &filter;
        auto count = check_digits(fn, steps);
        if (count) {
            require(count == 1 && steps[first].guarded.kind == Guarded::digit_query &&
                        steps[first].guarded.operand == 9 && steps[first].guarded.tag == 48 &&
                        steps[last].guarded.kind == Guarded::checked_digits &&
                        steps[last].args[1].id() == 4 && steps[last].literal == byte_word(48),
                    "radix query did not retain the checked input and bias");
        } else
            require(steps[first].guarded.kind == Guarded::none && steps[last].guarded.kind == Guarded::none,
                    "a rejected radix query changed only one path");
        return count;
    };
    ByteBitmap bits{};
    for (unsigned x = 0; x < 256; ++x)
        if (x - 48u >= 10)
            bits[x / 8] |= static_cast<uint8_t>(1u << (x % 8));
    require(match(ByteFilter{bits}, direct) && match(ByteFilter{ByteClass{255, 58, 246}}, direct),
            "valid decimal check rejected");
    for (unsigned x = 0; x < 256; ++x) {
        auto wrong = bits;
        wrong[x / 8] ^= static_cast<uint8_t>(1u << (x % 8));
        require(!match(ByteFilter{wrong}, direct), "inexact byte set replaced a decimal check");
    }
    for (auto edge : {bypass, rejoin, observe, saved, other})
        require(!match(ByteFilter{bits}, edge), "radix check crossed a branch, observer or input");
}
void reduction_targets() {
    using namespace x64::value_code;
    auto check = [](x64::Target target, bool vector, bool bitmap, bool counts) {
        Program p;
        ByteClasses classes(p);
        Steps steps;
        auto add = [&](ByteUse use, const ByteFilter* filter = nullptr) {
            x64::value_code::Step step("byte_query", Instruction{});
            step.args[4] = Arg::imm(ByteQuery{Predicate::equal, use, false, false}.encode());
            step.byte_filter = filter;
            steps.push_back(step);
        };
        add(ByteUse::count);
        add(ByteUse::odd);
        add(ByteUse::all);
        add(ByteUse::first_false);
        add(ByteUse::any);
        add(ByteUse::first_true);
        add(ByteUse::first_true, classes.remember(ByteFilter{ByteBitmap{5}}));
        add(ByteUse::first_true, classes.remember(ByteFilter{ByteClass{31, 3, 1}}));
        add(ByteUse::flags);
        add(ByteUse::positions);
        auto n = classes.bind_spans(steps, target);
        require(n.positions == unsigned(counts) && (steps[9].args[4].kind == Arg::Kind::address) == counts,
                "position CPU contract");
        require(n.reductions == 5u * vector + bitmap + 2u * counts, "CPU byte reduction eligibility");
        auto name = [&](unsigned i) { return steps[i].args[5].text; };
        require(!name(0).empty() == counts && name(0) == name(1) && !name(2).empty() == vector &&
                    name(2) == name(3) && name(4) == name(5) && !name(6).empty() == bitmap &&
                    name(8).empty() && name(9).empty(),
                "reduction sharing and feature gates");
        if (vector)
            require(name(4) != name(2) && name(4) != name(7) && name(7) != name(6),
                    "distinct byte predicates share no reduction entry");
        obj::Image image;
        x64::Report report;
        classes.emit(image, target, report);
        require(report.avx == bitmap && report.avx2 == bitmap && report.popcnt == counts,
                "CPU receipt describes emitted reductions");
    };
    x64::Target target{};
    target.popcnt = true;
    check(target, true, false, false); // SSE2 ceiling, even on a POPCNT host
    target.avx = true;
    check(target, true, false, false);
    target.avx2 = true;
    target.popcnt = false;
    check(target, true, true, false);
    target.popcnt = true;
    check(target, true, true, true);
    target.scalar = true;
    check(target, false, false, false);
}
void byte_queries() {
    Program p;
    auto& k = p.kernels.emplace_back();
    k.type = Element::u8;
    k.symbol = "query";
    k.algorithm = Algorithm::matches;
    k.predicate = Predicate::lt;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "consume";
    fn.values = 4;
    const ByteQuery descriptor{BytePredicate::lt, ByteUse::positions, true, false};
    fn.code.push_back({Action::call,
                       4,
                       "hp_byte_query",
                       {Arg::value(2), Arg::value(3), Arg::addr(k.symbol), Arg::str("compare"),
                        Arg::imm(descriptor.encode()), Arg::str("positions")}});
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.kernels[0], wrong.functions[0].code[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid byte query was accepted");
    };
    reject([](auto& mask, auto&) { mask.predicate = Predicate::ge; });
    reject([](auto& mask, auto&) { mask.visible = true; });
    reject([](auto& mask, auto&) { mask.algorithm = Algorithm::count; });
    reject([](auto& mask, auto&) { mask.algorithm = Algorithm::flags; });
    reject([](auto&, auto& op) { op.args[4].bits |= uint64_t(ByteUse::flags) << 8; });
    auto flags = p;
    flags.kernels[0].algorithm = Algorithm::flags;
    flags.functions[0].code.front().args[4].bits |= uint64_t(ByteUse::flags) << 8;
    verify(flags);
    reject([](auto& mask, auto&) { mask.type = Element::i32; });
    reject([](auto&, auto& op) { op.args[4].bits |= 0x20000; });
    reject([](auto&, auto& op) { op.args[4].bits |= 0x80000000; });
    reject([](auto&, auto& op) { op.args[4].bits |= 0xff00; });
    reject([](auto&, auto& op) { op.args[5] = Arg{}; });
    reject([](auto&, auto& op) { op.target = "hp_indices_f64"; });

    auto& typed = fn.code.front();
    typed.target = "hp_byte_positions";
    typed.args[3] = Arg::str(std::string("compare") + '\0' + "columns");
    typed.args[5] = Arg::value(2);
    verify(p);
    reject([](auto&, auto& op) { op.args[3] = Arg::str("compare"); });
    reject([](auto&, auto& op) { op.args[5] = Arg::str("u32"); });
    reject([](auto&, auto& op) { op.args[4].bits |= uint64_t(ByteUse::count) << 8; });
    typed.target = "hp_byte_select";
    verify(p);
    reject([](auto&, auto& op) { op.args[4].bits |= uint64_t(ByteUse::first_true) << 8; });
    reject([](auto&, auto& op) { op.target = "hp_byte_select_text"; });
    typed.target = "hp_byte_select_text";
    typed.args[3].text += std::string(1, '\0') + "decode";
    verify(p);
    reject(
        [](auto&, auto& op) { op.args[3].text = std::string("compare") + std::string(2, '\0') + "decode"; });
    reject([](auto&, auto& op) { op.args[5] = Arg::str("text"); });
    reject([](auto&, auto& op) { op.target = "hp_byte_positions"; });

    auto& cut = fn.code.front();
    cut.target = "hp_filtered_text";
    std::string spec{',', ByteThreshold{0, Predicate::lt, false}.mode(), '\0',
                     ByteThreshold{0, Predicate::lt, true}.mode()};
    spec += std::string("cut") + '\0' + "keep" + '\0' + "slice" + '\0' + "decode";
    cut.args = {Arg::value(2),  Arg::value(3),       Arg::value(1),
                Arg::str(spec), Arg::addr(k.symbol), Arg::addr(k.symbol)};
    verify(p);
    reject([](auto& mask, auto&) { mask.predicate = Predicate::ne; });
    reject([](auto& mask, auto&) { mask.algorithm = Algorithm::flags; });
    reject([](auto&, auto& op) { op.args[3].text[3] = 0; });
    reject([](auto&, auto& op) { op.args[3].text.resize(4); });
    reject([](auto&, auto& op) { op.args[5] = Arg{}; });
}
void system_imports() {
    for (const auto& api : host::imports) {
        Program p;
        auto& fn = p.functions.emplace_back();
        fn.symbol = "import_test";
        fn.values = 4;
        fn.code.push_back(
            {Action::call,
             4,
             "hp_system",
             {api.dyad() ? Arg::value(2) : Arg{}, Arg::value(3), Arg::addr(std::string(api.symbol)),
              Arg::str("import"), Arg::imm(host::index(api))}});
        fn.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
        verify(p);
        auto reject = [&](auto corrupt) {
            auto wrong = p;
            corrupt(wrong.functions[0], wrong.functions[0].code[0].args);
            try {
                verify(wrong);
            } catch (const std::logic_error&) {
                return;
            }
            throw std::runtime_error("invalid operating system import was accepted");
        };
        reject([](auto&, auto& args) { args[2] = Arg::addr("unlisted"); });
        reject([](auto&, auto& args) { args[2] = Arg::imm(0); });
        reject([](auto&, auto& args) { args[4] = Arg::imm(UINT64_MAX); });
        reject([](auto&, auto& args) { args[4] = Arg{}; });
        reject([&](auto&, auto& args) { args[4] = Arg::imm((host::index(api) + 1) % host::imports.size()); });
        reject([&](auto&, auto& args) { args[0] = api.dyad() ? Arg{} : Arg::value(2); });
        reject([&](auto& f, auto&) { f.symbol = api.symbol; });
        reject([&](auto& f, auto&) { f.symbol = api.external; });
    }
}
void request_paths() {
    using namespace x64::value_code;
    using rt::transient::RequestEntry;
    using Op = x64::value_code::Step;
    Function fn{};
    fn.values = 6;
    fn.request = true;
    fn.code = {{Action::jump_unless, 0, "other", {Arg::value(2)}},
               {Action::call, 4, "hp_call_now", {}},
               {Action::finish, 0, "", {Arg::value(4)}},
               {Action::label, 0, "other", {}},
               {Action::call, 5, "hp_call_now", {}},
               {Action::finish, 0, "", {Arg::value(5)}}};
    Steps plan;
    for (const auto& op : fn.code)
        plan.push_back(op.action == Action::call ? Op("forward", op) : Op(Op::Mode::branch, op));
    auto kind = [&] { return request_entry(fn, plan); };
    require(kind() == RequestEntry::transfer, "every exit transfers");
    fn.code[2].args[0] = Arg::value(3);
    require(kind() == RequestEntry::general, "child reply replaced");
    fn.code[2].args[0] = Arg::value(4);
    fn.code[4].target = "hp_guard";
    plan[4] = Op("guard", fn.code[4]);
    require(kind() == RequestEntry::general, "mixed child and pure exit");
    fn.code[1].target = "hp_guard";
    plan[1] = Op("guard", fn.code[1]);
    require(kind() == RequestEntry::calculation, "pure branches");
    plan[4] = Op("dynamic", fn.code[4]);
    require(kind() == RequestEntry::general, "unproved dynamic call");
    plan[4] = Op("assert", fn.code[4]);
    require(kind() == RequestEntry::calculation, "true-only assertion");
    fn.request = false;
    require(kind() == RequestEntry::general, "ordinary equation");
}
void immediate_requests() {
    Program p;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "immediate";
    fn.values = 10;
    fn.code = {
        {Action::call,
         4,
         "hp_call_now",
         {Arg::value(2), Arg{}, Arg::value(3), Arg::str("build"), Arg::str("perform")}},
        {Action::call, 5, "hp_read_field", {Arg::value(4), Arg{}, Arg::str("item"), Arg::str("field")}},
        {Action::call, 6, "hp_shared", {Arg{}, Arg::value(5), Arg{}, Arg::str("new")}},
        {Action::call, 7, "hp_shared_now", {Arg::value(2), Arg::value(5), Arg::str("read"), Arg::str("run")}},
        {Action::call,
         9,
         "hp_shared_value",
         {Arg::value(2), Arg::value(5), Arg::str("read"), Arg::str("run"), Arg::str("field")}},
        {Action::call, 10, "hp_stateful", {Arg::value(5), Arg::value(2), Arg{}, Arg::str("private")}},
        {Action::finish, 0, {}, {Arg::value(5)}}};
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid immediate request or field borrow was accepted");
    };
    reject([](auto& c) { c[0].args[4] = Arg{}; });
    reject([](auto& c) { c[0].args[1] = Arg::str("wrong"); });
    reject([](auto& c) { c[0].args[5] = Arg::value(3); });
    reject([](auto& c) { c[1].args[2] = Arg::str(""); });
    reject([](auto& c) { c[1].args[0] = Arg::value(1); });
    reject([](auto& c) { c[2].args[1] = Arg{}; });
    reject([](auto& c) { c[3].args[2] = Arg{}; });
    reject([](auto& c) { c[4].args[4] = Arg{}; });
    reject([](auto& c) { c[4].args[1] = Arg::str("unit"); });
    reject([](auto& c) { c[5].args[0] = Arg{}; });
    reject([](auto& c) { c[5].args[1] = Arg::str("step"); });
    reject([](auto& c) { c[5].args[2] = Arg::value(3); });
    reject([](auto& c) {
        c.insert(c.begin() + 2, {Action::call, 8, "hp_retire", {Arg::value(5), Arg::value(4)}});
    });
    reject([](auto& c) {
        c.insert(c.begin() + 2, {Action::call,
                                 8,
                                 "hp_consume_update",
                                 {Arg::value(1), Arg::value(4), Arg::value(3), Arg::str("change")}});
    });
    fn.code[1].args[0] = Arg::value(3);
    verify(p);
    reject([](auto& c) {
        c.insert(c.begin() + 2, {Action::call,
                                 8,
                                 "hp_tail_update",
                                 {Arg::value(1), Arg::value(3), Arg::value(2), Arg::str("change")}});
    });

    fn.code = {
        {Action::call, 4, "hp_self", {Arg{}, Arg{}, Arg{}, Arg::str("function")}},
        {Action::call, 5, "hp_cell_vector", {Arg::value(2), Arg::value(3), Arg::value(4), Arg::str("price")}},
        {Action::exit_if, 0, {}, {Arg::value(5), Arg::value(5)}},
        {Action::finish, 0, {}, {Arg::value(3)}}};
    verify(p);
    reject([](auto& c) { c[1].args[0] = Arg::value(3); });
    reject([](auto& c) { c[1].args[2] = Arg::value(2); });
    reject([](auto& c) { c[1].args[3] = Arg::str(std::string("a\0b", 3)); });
    reject([](auto& c) { c[2].args[1] = Arg::value(3); });
    reject([](auto& c) { c[3].args[0] = Arg::value(5); });
}

void small_records() {
    Program p;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "records";
    fn.values = 6;
    fn.code = {{Action::call,
                4,
                "hp_fields_4",
                {Arg::value(2), Arg::value(3), Arg::str(std::string("a\0b\0c\0d", 7)), Arg::str("record"),
                 Arg::value(3), Arg::value(2)}},
               {Action::call, 5, "hp_read_tag", {Arg::value(4), Arg{}, Arg::str("answer"), Arg::str("test")}},
               {Action::exit_unless, 0, {}, {Arg::value(5), Arg::value(4)}},
               {Action::finish, 0, {}, {Arg::value(5)}}};
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid record layout or tag was accepted");
    };
    reject([](auto& c) { c[0].target = "hp_fields_5"; });
    reject([](auto& c) { c[0].args[2] = Arg::str(std::string("a\0b\0c", 5)); });
    reject([](auto& c) { c[0].args[2] = Arg::str(std::string("a\0b\0b\0d", 7)); });
    reject([](auto& c) { c[0].args[2] = Arg::str(std::string("z\0b\0c\0d", 7)); });
    reject([](auto& c) { c[0].args[5] = Arg{}; });
    reject([](auto& c) { c[2].action = Action::exit_if; });
    reject([](auto& c) { c.erase(c.begin() + 2); });
    reject([](auto& c) { c[2].args[1] = Arg::value(5); });
    reject([](auto& c) { c[2].args[0] = Arg::value(4); });
}

void tail_returns() {
    Program p;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "reenter";
    fn.values = 6;
    fn.code.push_back({Action::call, 4, "hp_self", {Arg{}, Arg{}, Arg{}, Arg::str("self")}});
    fn.code.push_back({Action::call,
                       5,
                       "hp_recur",
                       {Arg::value(4), Arg::value(2), Arg::value(3), Arg::str("loop"), Arg::imm(0)}});
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(5)}});
    verify(p);
    fn.code[1].args[4] = Arg::str("perform");
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid tail call was accepted");
    };
    reject([](auto& c) { c[1].args[0] = Arg::value(2); });
    reject([](auto& c) { c[1].args[4] = Arg::imm(1); });
    reject([](auto& c) { c[1].args[4] = Arg{}; });
    reject([](auto& c) { c[2].args[0] = Arg::value(3); });
    reject([](auto& c) { c.pop_back(); });
    reject([](auto& c) {
        c.insert(c.begin() + 2, {Action::call, 6, "hp_retire", {Arg::value(5), Arg::value(4)}});
    });
    fn.code.insert(
        fn.code.begin() + 1,
        {Action::call, 6, "hp_tail_join", {Arg::value(2), Arg::value(3), Arg{}, Arg::str("append")}});
    fn.code[2].args[1] = Arg::value(6);
    verify(p);
    reject([](auto& c) { c[1].args[0] = Arg::value(1); });
    reject([](auto& c) { c[1].args[0] = Arg::value(4); });
    reject([](auto& c) { c[1].args[1] = Arg::value(2); });
    reject([](auto& c) { c[2].args[1] = Arg::value(2); });
    reject([](auto& c) { c[1].args[3] = Arg{}; });
}

void column_arithmetic() {
    Program p;
    auto& k = p.kernels.emplace_back();
    k.type = Element::f32;
    k.symbol = "fields";
    k.nodes = {{Op::right}, {Op::left}, {Op::mul, 0, 1}};
    k.result = 2;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "apply";
    fn.values = 4;
    ColumnFormula spec{"f32", {{3, "price"}, {3, "units"}}};
    auto data = spec.encode();
    fn.code.push_back(
        {Action::call,
         4,
         "hp_column_map",
         {Arg::value(2), Arg::addr(k.symbol), Arg::str(data), Arg::str("formula"), Arg::imm(data.size())}});
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.kernels[0], wrong.functions[0].code[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid record arithmetic was accepted");
    };
    reject([](auto& mask, auto&) { mask.type = Element::f64; });
    reject([](auto& mask, auto&) { mask.algorithm = Algorithm::sum; });
    reject([](auto& mask, auto&) { mask.broadcast = true; });
    reject([](auto&, auto& op) { op.args[4].bits++; });
    reject([](auto&, auto& op) { op.args[1] = Arg{}; });
    reject([](auto&, auto& op) { op.args[2].text[3] = 4; });
    reject([](auto&, auto& op) { op.args[2].text.back() = 'x'; });
    reject([](auto&, auto& op) {
        auto bad = ColumnFormula{"f32", {{3, "price"}}}.encode();
        op.args[2] = Arg::str(bad);
        op.args[4] = Arg::imm(bad.size());
    });
}
void index_rules() {
    Program p;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "lookup";
    fn.values = 5;
    fn.code.push_back(
        {Action::call, 4, "hp_index_rule", {Arg::value(2), Arg::value(3), Arg::imm(0), Arg::str("query")}});
    fn.code.push_back(
        {Action::call, 5, "hp_first_duplicate", {Arg::value(4), Arg::value(3), Arg{}, Arg::str("count")}});
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(5)}});
    verify(p);
    auto reject = [&](size_t i, size_t arg, Arg replacement) {
        auto bad = p;
        bad.functions[0].code[i].args[arg] = replacement;
        try {
            verify(bad);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid search arguments were accepted");
    };
    reject(0, 0, Arg{});
    reject(0, 1, Arg::imm(2));
    reject(0, 2, Arg::imm(2));
    reject(1, 0, Arg::imm(1));
    reject(1, 2, Arg::value(2));
    fn.code[0].target = "hp_box_field";
    fn.code[0].args[2] = Arg::str("id");
    verify(p);
    reject(0, 2, Arg::str(""));
    reject(0, 2, Arg::imm(0));
    auto& query = fn.code[0];
    query.args[2] = {};
    for (auto target :
         {"hp_accepts", "hp_mix_as", "hp_represent", "hp_insert_up", "hp_insert_down", "hp_dynamic_field",
          "hp_dynamic_focus", "hp_probe", "hp_probe_exists", "hp_probe_value"}) {
        query.target = target;
        verify(p);
        reject(0, 0, Arg{});
        reject(0, 1, Arg::imm(0));
        reject(0, 2, Arg::value(2));
    }
    query.target = "hp_convert_column";
    query.args[2] = Arg::str("ready");
    query.args[4] = Arg::value(1);
    query.args[5] = Arg::str("call");
    verify(p);
    reject(0, 0, Arg{});
    reject(0, 2, Arg::str(""));
    reject(0, 2, Arg::str(std::string("ok") + '\0' + "bad"));
    reject(0, 4, Arg::imm(0));
    reject(0, 5, Arg{});
    query.args[4] = {};
    query.args[5] = {};
    query.target = "hp_positions";
    query.args[2] = Arg::str("search");
    verify(p);
    reject(0, 0, Arg{});
    reject(0, 2, Arg::value(2));
    query.target = "hp_select_field";
    query.args[2] = Arg::str("id");
    query.args[3] = Arg::str(std::string("select") + '\0' + "field");
    verify(p);
    reject(0, 2, Arg::str(""));
    reject(0, 3, Arg::str("one"));
    query.args[2] = {};
    query.args[3] = Arg::str("query");
    query.target = "hp_field_names";
    query.args[0] = {};
    verify(p);
    reject(0, 0, Arg::value(2));
    query.target = "hp_raise";
    verify(p);
    reject(0, 0, Arg::value(2));
    reject(0, 1, Arg::str("text"));
    query.target = "hp_raise_text";
    query.args[1] = Arg::str("text");
    verify(p);
    reject(0, 1, Arg::value(3));
    reject(0, 2, Arg::value(2));
    query.args[1] = Arg::value(3);
    query.target = "hp_form_info";
    verify(p);
    reject(0, 0, Arg::value(2));
    reject(0, 2, Arg::imm(0));
    query.target = "hp_form_part";
    query.args[2] = Arg::imm(form_fields.size() - 1);
    verify(p);
    reject(0, 0, Arg::value(2));
    reject(0, 2, Arg::imm(form_fields.size()));
    reject(0, 2, Arg{});
    query.target = "hp_named_field";
    query.args[2] = Arg::value(2);
    verify(p);
    reject(0, 1, Arg{});
    reject(0, 2, Arg::str("name"));
    fn.code = {{Action::call,
                4,
                "hp_index_value",
                {Arg::value(2), Arg::value(3), Arg::value(1), Arg::str("bdata.id")}},
               {Action::exit_if, 0, {}, {Arg::value(4), Arg::value(4)}},
               {Action::finish, 0, {}, {Arg::value(3)}}};
    verify(p);
    reject(0, 0, Arg{});
    reject(0, 3, Arg::str("n..a"));
    reject(0, 3, Arg::str("bnodata"));
    reject(1, 1, Arg::value(3));
    reject(2, 0, Arg::value(4));
    fn.code[0].target = "hp_ordered_lookup";
    fn.code[0].args[2] = Arg::imm(0);
    fn.code[0].args[3] = Arg::str(std::string("k\0v\0g\0y", 7));
    verify(p);
    reject(0, 2, Arg::imm(2));
    reject(0, 3, Arg::str(std::string("k\0v\0g", 5)));
    reject(0, 3, Arg::str(std::string("k\0\0g\0y", 6)));
    reject(1, 1, Arg::value(3));
    reject(2, 0, Arg::value(4));
}

void column_rules() {
    Program p;
    auto& fn = p.functions.emplace_back();
    fn.symbol = "pair";
    fn.values = 4;
    auto plan = encode_columns({{2, "", "id"}, {3, "score", "value"}});
    fn.code.push_back({Action::call,
                       4,
                       "hp_column_rule",
                       {Arg::value(2), Arg::str(plan), Arg::imm(plan.size()), Arg::str("pair")}});
    fn.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    for (auto corrupt :
         {std::string{}, plan.substr(1), plan.substr(0, plan.size() - 1), encode_columns({{1, "", "item"}}),
          encode_columns({{2, "", ""}}), encode_columns({{2, "", "id"}, {3, "x", "id"}}),
          encode_columns({{2, "name", ""}, {3, "x", "id"}})}) {
        auto bad = p;
        auto& op = bad.functions[0].code[0];
        op.args[1] = Arg::str(corrupt);
        op.args[2] = Arg::imm(corrupt.size());
        try {
            verify(bad);
        } catch (const std::logic_error&) {
            continue;
        }
        throw std::runtime_error("invalid record layout was accepted");
    }
}

void update_transfers() {
    Program p;
    auto& f = p.functions.emplace_back();
    f.symbol = "writer";
    f.values = 5;
    f.code.push_back({Action::call, 4, "hp_iota", {Arg{}, Arg::value(2), Arg{}, Arg::str("data")}});
    f.code.push_back({Action::call,
                      5,
                      "hp_consume_update",
                      {Arg::value(1), Arg::value(4), Arg::value(3), Arg::str("change")}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(5)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("unsafe update was accepted");
    };
    for (const auto& suffix : {std::string{}, std::string{"_at"}}) {
        f.code[1].target = "hp_consume_update" + suffix;
        f.code[1].args[1] = Arg::value(4);
        verify(p);
        reject([](auto& c) { c[1].args[1] = Arg::value(2); });
        reject([](auto& c) { c[1].args[2] = Arg::value(4); });
        reject([](auto& c) { c[1].args[0] = Arg::value(4); });
        reject([&](auto& c) { c[1].target = "hp_tail_update" + suffix; });
        reject([](auto& c) { c[2].args[0] = Arg::value(4); });
        f.code[1].target = "hp_tail_update" + suffix;
        f.code[1].args[1] = Arg::value(2);
        verify(p);
        reject([](auto& c) { c[2].args[0] = Arg::value(2); });
    }
}

void read_only_inputs() {
    Program p;
    auto& f = p.functions.emplace_back();
    f.symbol = "slice";
    f.values = 6;
    f.code.push_back(
        {Action::call, 4, "hp_borrow_drop", {Arg::value(2), Arg::value(3), {}, Arg::str("drop")}});
    f.code.push_back(
        {Action::call, 5, "hp_borrow_take", {Arg::value(2), Arg::value(4), {}, Arg::str("take")}});
    f.code.push_back({Action::call, 6, "hp_fold_add", {Arg{}, Arg::value(5), Arg::str(""), Arg::str("sum")}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(6)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid borrowed range was accepted");
    };
    reject([](auto& c) { c[3].args[0] = Arg::value(4); });
    reject([](auto& c) { c[2].args[0] = Arg::value(5); });
    reject([](auto& c) { c[2].target = "hp_call"; });
    reject([](auto& c) { c[0].args[1] = Arg{}; });
    reject([](auto& c) { c[1].target = "hp_consume_take"; });
    reject([](auto& c) {
        c[2].target = "hp_retire";
        c[2].args = {Arg::value(5), Arg::value(4)};
    });
    f.code[0] = {Action::call, 4, "hp_borrow_utf8", {Arg{}, Arg::value(3), {}, Arg::str("text")}};
    f.code[1] = {
        Action::call, 5, "hp_borrow_select", {Arg::value(4), Arg::value(2), Arg::str(""), Arg::str("range")}};
    verify(p);
    reject([](auto& c) { c[0].args[0] = Arg::value(2); });
    reject([](auto& c) { c[1].args[2] = Arg{}; });
    reject([](auto& c) { std::swap(c[1].args[0], c[1].args[1]); });
    reject([](auto& c) { c[1].target = "hp_select"; });
}

void word_maps() {
    using S = StepOp;
    using T = Scalar;
    Program p;
    auto& k = p.recurrences.emplace_back();
    k.symbol = "word_map";
    k.shape = {T::none, T::f32, false, false, T::u32};
    k.code = {{S::state, T::none}, {S::input, T::f32}, {S::retype, T::u32, 1}, {S::yield, T::none, 2}};
    auto& f = p.functions.emplace_back();
    f.symbol = "read_words";
    f.values = 4;
    f.code.push_back({Action::call,
                      4,
                      "hp_word_kernel",
                      {Arg::value(2), Arg::addr(k.symbol), Arg::str(k.layout()), Arg::str("words")}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code[0], wrong.recurrences[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid word map was accepted");
    };
    reject([](auto& op, auto&) { op.args[2].text.pop_back(); });
    reject([](auto& op, auto&) { op.target = "hp_countdown_kernel"; });
    reject([](auto&, auto& loop) { loop.visible = true; });
    reject([](auto&, auto& loop) { loop.code[2].a = 0; });
    reject([](auto&, auto& loop) { loop.code[2].type = T::u64; });
    reject([](auto&, auto& loop) { loop.code[2] = {S::add, T::f32, 1, 1}; });
    reject([](auto&, auto& loop) { loop.shape.scan = true; });
    reject([](auto&, auto& loop) { loop.shape.countdown = true; });
    k.shape.output = T::label;
    k.labels = {"ready"};
    k.code[2] = {S::literal, T::label, 0, 0, 0};
    f.code[0].args[2] = Arg::str(k.layout());
    verify(p);
    reject([](auto&, auto& loop) { loop.code[2].bits = 1; });
    reject([](auto&, auto& loop) { loop.labels.clear(); });
    reject([](auto&, auto& loop) { loop.labels[0] = "changed"; });
    reject([](auto&, auto& loop) { loop.labels[0].resize(256); });
}

void record_recurrences() {
    using T = Scalar;
    using S = StepOp;
    Program p;
    auto& k = p.recurrences.emplace_back();
    k.symbol = "carry";
    k.shape = {T::u32, T::u8, true};
    k.fields = {{"count", T::u32}, {"last", T::u8}};
    k.code = {{S::state, T::u32},         {S::input, T::u8},          {S::state, T::u8},
              {S::assign, T::none, 0, 0}, {S::assign, T::none, 1, 1}, {S::yield, T::none}};
    auto& f = p.functions.emplace_back();
    f.symbol = "drive";
    f.values = 4;
    f.code.push_back({Action::call,
                      4,
                      "hp_record_reduce",
                      {Arg::value(2), Arg::value(3), Arg::value(1), Arg::str("count"), Arg::addr(k.symbol),
                       Arg::str(k.layout())}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code[0], wrong.recurrences[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid record recurrence was accepted");
    };
    reject([](auto& op, auto&) { op.args[5].text.pop_back(); });
    reject([](auto& op, auto& r) {
        op.target = "hp_step_reduce";
        op.args[5] = Arg::imm(r.shape.encode());
    });
    reject([](auto&, auto& r) { r.fields[1].type = T::u16; });
    reject([](auto&, auto& r) { r.fields[1].name = "count"; });
    reject([](auto&, auto& r) { r.code[2].op = S::literal; });
    reject([](auto&, auto& r) { r.code[3].a = 1; });
    reject([](auto&, auto& r) { r.code[4].b = 0; });
    reject([](auto&, auto& r) { r.code[4].a = 3; });
    reject([](auto&, auto& r) { r.code.erase(r.code.begin() + 4); });
    reject([](auto&, auto& r) { r.visible = true; });
    auto& op = f.code.front();
    op.target = "hp_segment_record";
    op.args[3] = Arg::str(std::string(16, '\0') + std::string("cut\0map", 7));
    k.shape.scan = false;
    op.args[5] = Arg::str(k.layout());
    verify(p);
    reject([](auto& c, auto&) { c.args[3].text.erase(0, 1); });
    reject([](auto& c, auto&) { c.args[3].text[7] = 1; });
    reject([](auto& c, auto&) { c.args[3].text[9] = 1; });
    reject([](auto& c, auto&) { c.args[3].text.back() = 0; });
    reject([](auto& c, auto& r) {
        r.shape.scan = true;
        c.args[5].text = r.layout();
    });
}

void recurrences() {
    using S = StepOp;
    using T = Scalar;
    Program p;
    auto& k = p.recurrences.emplace_back();
    k.symbol = "spaces";
    k.shape = {T::u32, T::u8, false};
    k.code = {{S::state, T::u32},        {S::input, T::u8},        {S::literal, T::u8, 0, 0, 32},
              {S::equal, T::flag, 1, 2}, {S::skip, T::none, 3, 8}, {S::literal, T::u32, 0, 0, 1},
              {S::add, T::u32, 0, 5},    {S::yield, T::none, 6},   {S::yield, T::none, 0}};
    auto& f = p.functions.emplace_back();
    f.symbol = "consume";
    f.values = 4;
    f.code.push_back({Action::call,
                      4,
                      "hp_step_reduce",
                      {Arg::value(2), Arg::value(3), Arg::value(1), Arg::str("count"), Arg::addr(k.symbol),
                       Arg::imm(k.shape.encode())}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code[0], wrong.recurrences[0].code);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid recurrence was accepted");
    };
    reject([](auto&, auto& c) { c[4].b = 7; });
    reject([](auto&, auto& c) { c[4].b = 9; });
    reject([](auto&, auto& c) { c[4].a = 1; });
    reject([](auto&, auto& c) { c[8].a = 6; }); // guard-local value escapes
    reject([](auto&, auto& c) { c[2].bits = 256; });
    reject([](auto&, auto& c) { c[3].a = 4; });
    reject([](auto&, auto& c) { c[6].b = 2; });
    reject([](auto&, auto& c) { c[6].type = T::i32; });
    reject([](auto& op, auto&) { op.args[2] = Arg{}; });
    reject([](auto& op, auto&) { op.args[4] = Arg::addr("unknown"); });
    reject([](auto& op, auto&) { op.args[5].bits |= 1ull << 32; });
    reject([](auto& op, auto&) { op.args[5].bits ^= 1u << 16; });
    f.code[0].target = "hp_segment_fold";
    f.code[0].args[3] = Arg::str(std::string(8, '\0') + "cut" + '\0' + "map");
    verify(p);
    reject([](auto& op, auto&) { op.args[3].text.resize(8); });
    reject([](auto& op, auto&) { op.args[3].text[11] = 'x'; });
    reject([](auto& op, auto&) { op.args[3].text[8] = '\0'; });
    reject([](auto& op, auto&) { op.args[5].bits ^= 1u << 16; });
    k.shape.countdown = true;
    f.code[0] = {Action::call,
                 4,
                 "hp_countdown_kernel",
                 {Arg::value(2), Arg::addr(k.symbol), Arg::imm(k.shape.encode()), Arg::str("countdown")}};
    verify(p);
    reject([](auto& op, auto&) { op.args[2].bits ^= 1u << 17; });
    reject([](auto& op, auto&) { op.args[1] = Arg::addr("unknown"); });
    reject([](auto& op, auto&) { op.args[2] = Arg{}; });
    reject([&](auto& op, auto&) {
        op = {Action::call,
              4,
              "hp_step_reduce",
              {Arg::value(2), Arg::value(3), Arg::value(1), Arg::str("count"), Arg::addr(k.symbol),
               Arg::imm(k.shape.encode())}};
    });
    k.shape.scan = true;
    require(!k.valid(), "counter accepted as a scan");
    k.shape.scan = false;
    k.visible = true;
    require(!k.valid(), "counter exposed as an array reduction");
}

void byte_cells() {
    Program p;
    auto& k = p.byte_maps.emplace_back();
    k.symbol = "digits";
    k.input_bytes = 1;
    k.widths = {4, 4};
    k.table = "0123456789ABCDEF";
    auto& f = p.functions.emplace_back();
    f.symbol = "convert";
    f.values = 4;
    f.code.push_back(
        {Action::call,
         4,
         "hp_byte_rank",
         {Arg::value(2), Arg::value(3), Arg::addr(k.symbol), Arg::str("row"), Arg::imm(k.dimensions())}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code[0], wrong.byte_maps[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid byte cell mapping was accepted");
    };
    reject([](auto&, auto& m) { m.table.pop_back(); });
    reject([](auto&, auto& m) { m.widths = {4, 3}; });
    reject([](auto&, auto& m) { m.widths = {4, 0, 4}; });
    reject([](auto&, auto& m) { m.input_bytes = 2; });
    reject([](auto& op, auto&) { op.args[2] = Arg::addr("unknown"); });
    reject([](auto& op, auto&) { op.args[4] = Arg::imm(2); });
    reject([](auto& op, auto&) { op.args[1] = Arg{}; });
    f.code[0].target = "hp_ascii_rank";
    f.code[0].args[5] = Arg::imm(0);
    const auto tags = std::string("ok") + '\0' + "bad" + '\0';
    f.code[0].args[3] = Arg::str(tags + std::string("row\0flat\0decode", 15));
    verify(p);
    reject([](auto&, auto& m) { m.table[1] = static_cast<char>(200); });
    reject([](auto& op, auto&) { op.args[3] = Arg::str("row"); });
    reject([](auto& op, auto&) { op.args[5] = Arg{}; });
    reject([](auto& op, auto&) { op.args[5] = Arg::imm(1); });
    reject([](auto& op, auto&) { op.args[5] = Arg::value(2); });
    f.code[0].args[3] = Arg::str(tags + std::string("row\0flat\0join\0decode", 20));
    f.code[0].args[5] = Arg::value(2);
    verify(p);
    reject([](auto& op, auto&) { op.args[5] = Arg{}; });
    f.code[0] = {Action::call,
                 4,
                 "hp_byte_kernel",
                 {Arg::value(2), Arg::addr(k.symbol), Arg::imm(k.dimensions()), Arg::str("fixed")}};
    verify(p);
    reject([](auto& op, auto&) { op.args[1] = Arg{}; });
    reject([](auto& op, auto&) { op.args[2] = Arg::imm(3); });
    reject([](auto& op, auto&) { op.args[2] = Arg::value(3); });
    f.code[0] = {Action::call,
                 4,
                 "hp_block_text",
                 {Arg::value(3), Arg::addr(k.symbol), Arg::str(std::string(5, '\0')), Arg::str("text"),
                  Arg::imm(k.dimensions())}};
    verify(p);
    reject([](auto& op, auto&) { op.args[2].text.pop_back(); });
    reject([](auto& op, auto&) { op.args[2].text[1] = 4; });
    reject([](auto& op, auto&) { op.args[2].text[2] = 1; });
    reject([](auto& op, auto&) { op.args[4] = Arg::imm(8); });
    reject([](auto&, auto& m) { m.table[1] = static_cast<char>(200); });
    f.code[0] = {Action::call,
                 4,
                 "hp_byte_kernel",
                 {Arg::value(2), Arg::addr(k.symbol), Arg::imm(k.dimensions()), Arg::str("fixed")}};
    k.mode = ByteMode::guarded;
    k.widths = {8};
    k.table.assign(512, '\0');
    k.table.back() = 1;
    require(k.valid(), "rejected private checked byte map");
    reject([](auto& op, auto& map) { op.args[2] = Arg::imm(map.dimensions()); });
    k.table.back() = 2;
    require(!k.valid(), "invalid status table accepted");
    k.table.back() = 1;
    k.visible = true;
    require(!k.valid(), "checked edit exported without its fallback");
    k.visible = false;
    k.mode = ByteMode::expansion;
    k.widths.assign(256, 0);
    k.widths[1] = 8;
    k.table.assign(2048, '\0');
    // Expansion kernels require private padding and cannot masquerade
    // as length-preserving cell kernels or escape as raw public symbols.
    reject([](auto& op, auto& map) { op.args[2] = Arg::imm(map.dimensions()); });
    f.code[0] = {Action::call,
                 4,
                 "hp_expand_fold",
                 {Arg::value(1), Arg::value(2), Arg::value(3), Arg::str(std::string("word\0join", 9)),
                  Arg::addr(k.symbol), Arg::imm(k.dimensions())}};
    verify(p);
    reject([](auto&, auto& m) { m.visible = true; });
    reject([](auto&, auto& m) { m.widths[0] = 9; });
    reject([](auto&, auto& m) { m.table[0] = 'x'; });
    reject([](auto&, auto& m) { m.widths.pop_back(); });
    reject([](auto&, auto& m) { m.table.pop_back(); });
    reject([](auto& op, auto&) { op.args[4] = Arg{}; });
    reject([](auto& op, auto&) { op.args[5] = Arg::imm(8); });
    reject([](auto& op, auto&) { op.target = "hp_expand_fold_text"; });
    reject([](auto& op, auto&) { op.target = "hp_expand_fold_decode"; });
    f.code[0].target = "hp_expand_tree_decode";
    f.code[0].args[3] = Arg::str(std::string("map\0join\0open\0text", 18));
    verify(p);
    reject([](auto& op, auto& m) {
        m.table[8] = static_cast<char>(200);
        op.args[5] = Arg::imm(m.dimensions());
    });
    f.code[0].target = "hp_expand_tree_text";
    f.code[0].args[3] = Arg::str(tags + std::string("map\0join\0open\0text", 18));
    verify(p);
    reject([](auto& op, auto& m) {
        m.table[8] = static_cast<char>(200);
        op.args[5] = Arg::imm(m.dimensions());
    });
    f.code[0] = {Action::call,
                 4,
                 "hp_utf8",
                 {Arg{}, Arg::value(2), Arg::str(std::string("ok") + '\0' + "error"), Arg::str("text")}};
    verify(p);
    reject([](auto& op, auto&) { op.args[2] = Arg::str("missing"); });
    reject([](auto& op, auto&) { op.args[2] = Arg::str(std::string("a") + '\0' + "a"); });
    reject([](auto& op, auto&) { op.args[2] = Arg::str(std::string("a") + '\0' + "b" + '\0' + "c"); });
    f.code[0] = {Action::call,
                 4,
                 "hp_join_tree",
                 {Arg{}, Arg::value(2), Arg::value(3), Arg::str("join"), Arg::str("boxed")}};
    verify(p);
    reject([](auto& op, auto&) { op.args[4] = Arg::str("field:"); });
    reject([](auto& op, auto&) { op.args[0] = Arg::value(1); });
    reject([](auto& op, auto&) { op.args[4] = Arg::str("invalid"); });
}

void translations() {
    Program p;
    auto& k = p.kernels.emplace_back();
    k.symbol = "advance";
    k.type = Element::i32;
    k.broadcast = true;
    k.nodes = {{Op::left}, {Op::right}, {Op::add, 0, 1}};
    k.sites.resize(3);
    k.result = 2;
    auto& f = p.functions.emplace_back();
    f.symbol = "run";
    f.values = 4;
    f.code.push_back({Action::call,
                      4,
                      "hp_advance_i32",
                      {Arg::value(2), Arg::value(3), Arg::addr(k.symbol), Arg::str("count"),
                       Arg::imm(uint64_t{1} << 31), Arg::str("change")}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code[0], wrong.kernels[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid repeated translation was accepted");
    };
    reject([](auto& op, auto&) { op.args[4] = Arg::value(3); });
    reject([](auto& op, auto&) { op.args[4] = Arg::imm(uint64_t{1} << 63); });
    reject([](auto& op, auto&) { op.args[5] = Arg::str(""); });
    reject([](auto&, auto& step) { step.broadcast = false; });
    reject([](auto&, auto& step) { step.nodes[2].op = Op::sub; });
    f.code[0] = {Action::call,
                 4,
                 "hp_advance_integer",
                 {Arg::value(2), Arg::value(3), Arg::imm(2), Arg::str("count"), Arg::imm(3)}};
    verify(p);
    reject([](auto& op, auto&) { op.args[2] = Arg::imm(uint64_t{1} << 63); });
    reject([](auto& op, auto&) { op.args[4] = Arg::imm(uint64_t{1} << 31); });
    reject([](auto& op, auto&) { op.args[0] = Arg{}; });
    f.code[0] = {Action::call, 4, "hp_advance_delta", {Arg::value(2), Arg::imm(2), Arg{}, Arg::str("count")}};
    verify(p);
    reject([](auto& op, auto&) { op.args[1] = Arg::value(2); });
    reject([](auto& op, auto&) { op.args[2] = Arg::imm(1); });
}

void iteration_abi() {
    Program p;
    auto& k = p.kernels.emplace_back();
    k.symbol = "repeat";
    k.algorithm = Algorithm::iterate;
    k.monad = true;
    k.nodes = {{Op::right}, {Op::literal, 0, 0, 0x3f800000}, {Op::sub, 1, 0}};
    k.result = 2;
    auto& f = p.functions.emplace_back();
    f.symbol = "iter";
    f.values = 4;
    f.code.push_back({Action::call,
                      4,
                      "hp_dense_iterate_f32",
                      {Arg::value(2), Arg::value(3), Arg::addr(k.symbol), Arg::str("repeat")}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto plan = schedule::floats(k, true, false);
    require(!plan.locations[0].memory, "iteration cannot reload the initial state");
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code[0], wrong.kernels[0]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid iterative kernel was accepted");
    };
    reject([](auto& op, auto&) { op.args[0] = Arg::imm(8); });
    reject([](auto& op, auto&) { op.args[1] = Arg{}; });
    reject([](auto& op, auto&) { op.target = "hp_reuse_iterate_f32"; }); // borrowed input
    reject([](auto& op, auto&) { op.target = "hp_dense_iterate_f64"; });
    reject([](auto& op, auto&) { op.target = "hp_dense_map_f32"; });
    reject([](auto&, auto& step) { step.monad = false; });
    reject([](auto&, auto& step) { step.visible = true; });
    reject([](auto&, auto& step) { step.nodes[1] = {Op::right}; });
    reject([](auto&, auto& step) { step.nodes[2] = {Op::fma, 0, 1, 0, 0}; });
}

void projected_abi() {
    Program p;
    Kernel loop;
    loop.symbol = "row_scale";
    loop.type = Element::f32;
    loop.third = Third::array;
    loop.broadcast = true;
    loop.nodes = {{Op::left}, {Op::third}, {Op::right}, {Op::mul, 0, 2}, {Op::add, 1, 3}};
    loop.result = 4;
    p.kernels.push_back(loop);
    loop.symbol = "packed_scale";
    loop.broadcast = false;
    p.kernels.push_back(loop);
    auto& f = p.functions.emplace_back();
    f.symbol = "project";
    f.values = 4;
    f.code.push_back({Action::call,
                      4,
                      "hp_dense_project_three_map_uniform_f32",
                      {Arg::value(2), Arg::value(3), Arg::addr("row_scale"), Arg::str("scale"), Arg::value(1),
                       Arg::addr("packed_scale")}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto frame = machine::layout(f);
#ifdef _WIN32
    constexpr unsigned outgoing = 48; // Home space and the fifth and sixth arguments.
#else
    constexpr unsigned outgoing = 16; // Our System V frame reserves a seventh argument and a rejected reply.
#endif
    for (auto id : {1, 2, 3}) {
        const auto offset = frame.slots[id];
        require(offset >= outgoing && offset % 8 == 0 && offset + 8 <= frame.size,
                "projection input outside the local frame");
        for (auto other = 1; other < id; ++other)
            require(offset != frame.slots[other], "simultaneously live projection inputs overlap");
    }
    auto reject = [&](auto corrupt) {
        auto wrong = p;
        corrupt(wrong.functions[0].code[0], wrong.kernels[1]);
        try {
            verify(wrong);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid projection tile was accepted");
    };
    reject([](auto& op, auto&) { op.args[5] = Arg{}; });
    reject([](auto& op, auto&) { op.args[5] = Arg::value(3); });
    reject([](auto& op, auto&) { op.args[5] = Arg::imm(8); });
    reject([](auto& op, auto&) { op.args[4] = Arg{}; });
    reject([](auto& op, auto&) { op.args[5] = op.args[2]; });
    reject([](auto&, auto& k) { k.algorithm = Algorithm::sum; });
    reject([](auto&, auto& k) { k.type = Element::f64; });
    reject([](auto&, auto& k) { k.nodes.back().op = Op::sub; });
    f.code[0].args[5] = Arg::imm(0); // statically long rows
    verify(p);
}

void graph() {
    Program p;
    auto& k = p.kernels.emplace_back();
    k.symbol = "double_input";
    k.monad = true;
    k.nodes = {{Op::right}, {Op::add, 0, 0}};
    k.result = 1;
    auto& f = p.functions.emplace_back();
    f.symbol = "apply";
    f.values = 4;
    f.code.push_back(
        {Action::call, 4, "hp_dense_map_f32", {Arg{}, Arg::value(3), Arg::addr(k.symbol), Arg::str("test")}});
    f.code.push_back({Action::finish, 0, {}, {Arg::value(4)}});
    verify(p);
    auto frame = machine::layout(f);
    require(frame.forwarded[4] && !frame.slots[4] && frame.slots[3], "return register forwarding");
    auto reject = [&](auto corrupt) {
        auto broken = p;
        corrupt(broken.functions[0], broken.kernels[0]);
        try {
            verify(broken);
        } catch (const std::logic_error&) {
            return;
        }
        throw std::runtime_error("invalid pass output was accepted");
    };
    reject([](auto& fn, auto&) { fn.code[0].target = "hp_reuse_map_f32"; });      // borrowed input
    reject([](auto& fn, auto&) { fn.code[0].target = "hp_reuse_left_map_f32"; }); // monad
    reject([](auto& fn, auto&) {
        fn.code.insert(fn.code.begin() + 1,
                       {Action::call, ++fn.values, "hp_retire", {Arg::value(4), Arg::value(3)}});
    });
    reject([](auto& fn, auto&) {
        fn.code.insert(fn.code.begin() + 1, {Action::call,
                                             ++fn.values,
                                             "hp_reuse_map_f32",
                                             {Arg{}, Arg::value(4), fn.code[0].args[2], Arg::str("test")}});
        // The original return still reads the overwritten input.
    });
    for (auto op : {"hp_consume_take", "hp_consume_drop", "hp_consume_join"}) {
        reject([op](auto& fn, auto&) {
            fn.code.insert(
                fn.code.begin() + 1,
                {Action::call, ++fn.values, op, {Arg::value(2), Arg::value(3), Arg{}, Arg::str("borrowed")}});
        });
        reject([op](auto& fn, auto&) {
            const bool join = std::string_view(op) == "hp_consume_join";
            fn.code.insert(fn.code.begin() + 1,
                           {Action::call,
                            ++fn.values,
                            op,
                            {Arg::value(join ? 4 : 2), Arg::value(join ? 3 : 4), Arg{}, Arg::str("stale")}});
        });
    }
    // Only the call producing the forwarded result may retire a
    // consumed input. Neither old name can be cleaned up again.
    for (Id stale : {4u, 5u})
        reject([stale](auto& fn, auto&) {
            fn.code.pop_back();
            fn.code.push_back({Action::call,
                               5,
                               "hp_reuse_map_f32",
                               {Arg{}, Arg::value(4), fn.code[0].args[2], Arg::str("test")}});
            fn.code.push_back({Action::call, 6, "hp_retire", {Arg::value(5), Arg::value(4)}});
            fn.code.push_back({Action::call, 7, "hp_retire", {Arg::value(6), Arg::value(stale)}});
            fn.code.push_back({Action::finish, 0, {}, {Arg::value(7)}});
            fn.values = 7;
        });
    reject([](auto&, auto& code) { code.nodes[1].a = 1; });
    reject([](auto&, auto& code) { code.nodes[0].bits = 1; });
    reject([](auto&, auto& code) { code.type = Element::f64; });
    reject([](auto&, auto& code) { code.monad = false; });
    reject([](auto&, auto& code) { code.broadcast = true; });
    reject([](auto&, auto& code) { code.nodes[0].op = Op::third; });
    reject([](auto&, auto& code) { code.third = Third::array; });
    reject([](auto& fn, auto& code) {
        code.algorithm = Algorithm::matrix;
        code.monad = false;
        code.nodes.clear();
        fn.code[0].target = "hp_dense_gram_f32";
        fn.code[0].args[0] = Arg::value(2); // Cannot mirror a product of distinct inputs.
    });
    reject([](auto& fn, auto&) { fn.code[0].args[4] = Arg::str("row"); });
    reject([](auto& fn, auto& code) {
        code.algorithm = Algorithm::axis_sum;
        fn.code[0].target = "hp_dense_axis_sum_f32";
    });
    reject([](auto& fn, auto&) { fn.code[0].args[1] = Arg::value(4); });
    reject([](auto& fn, auto&) { fn.code[0].args[2] = Arg::addr("unknown"); });
    reject([](auto& fn, auto&) { fn.code[0].args[2] = Arg{}; });
    reject([](auto& fn, auto&) { fn.code[0].args[1] = Arg::imm(3); });
    reject([](auto& fn, auto& code) {
        code.type = Element::i32;
        code.sites.resize(2);
        fn.code[0].target = "hp_chain_map_i32"; // no per-operation locations
    });
    reject([](auto& fn, auto& code) {
        code.type = Element::i32;
        code.nodes.clear();
        code.monad = false;
        code.algorithm = Algorithm::bounded_matrix;
        code.visible = true;
        fn.code[0].target = "hp_bounded_matrix";
        fn.code[0].args[0] = Arg::value(2);
    });
    reject([](auto& fn, auto& code) {
        code.algorithm = Algorithm::tree;
        fn.code[0].target = "hp_dense_sum_f32";
    });
    reject([](auto& fn, auto& code) {
        code.algorithm = Algorithm::window;
        code.width = 2;
        code.nodes = {{Op::right}, {Op::right, 0, 0, 1}, {Op::sub, 0, 1}};
        code.result = 2;
        fn.code[0].target = "hp_fixed_window_f32";
        fn.code[0].args[0] = Arg::imm(2);
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_quantified";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg::str("oddlt");
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_run_repeat"; // the next instruction returns it
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg{};
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_bitmap_count";
        fn.code[0].args[2] = Arg{};
    });
    reject([](auto& fn, auto& code) {
        code.nodes.clear();
        code.monad = false;
        code.algorithm = Algorithm::matches;
        fn.code[0].target = "hp_bitmap_build_f32"; // result must never escape
        fn.code[0].args[0] = Arg::value(2);
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_perm_up"; // exposing a private permutation
        fn.code[0].args[2] = Arg{};
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_perm_ends_down";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg{};
        fn.values = 5;
        fn.code.back().args[0] = Arg::value(5);
        // A bounded plan cannot be read as a full permutation.
        fn.code.insert(fn.code.begin() + 1,
                       Instruction{Action::call,
                                   5,
                                   "hp_perm_gather",
                                   {Arg::value(3), Arg::value(4), Arg::str(""), Arg::str("test")}});
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_rank_down"; // the input needs a plan
        fn.code[0].args[2] = Arg{};
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_repeat_records"; // a private plan cannot be returned
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg{};
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_repeat_inputs";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg{};
        fn.values = 5;
        fn.code.back().args[0] = Arg::value(5);
        fn.code.insert(fn.code.begin() + 1,
                       Instruction{Action::call,
                                   5,
                                   "hp_repeat_field",
                                   {Arg::value(4), Arg{}, Arg::str("item"), Arg::str("test")}});
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_run_abs";
        fn.code[0].args[2] = Arg{};
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_sample_range";
        fn.code[0].args[0] = Arg::imm(18);
        fn.code[0].args[2] = Arg{};
    });
    reject([](auto& fn, auto& code) {
        code.nodes.clear();
        code.monad = false;
        code.algorithm = Algorithm::count;
        code.predicate = Predicate::lt;
        fn.code[0].target = "hp_rank_at_f32";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[4] = fn.code[0].args[2]; // both comparisons strict
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_sample_extent";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg::imm(2); // only take or drop
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_sample_gather";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg::str(""); // missing logical length
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_take_rows";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg::str("");
        fn.code[0].args[4] = Arg::value(2); // final result observes abbreviated rows
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_sample_take_rows";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg::value(1);
        fn.code[0].args[4] = Arg::value(3); // take below uses another count
        fn.code.insert(fn.code.begin() + 1,
                       Instruction{Action::call,
                                   ++fn.values,
                                   "hp_take",
                                   {Arg::value(2), Arg::value(4), Arg{}, Arg::str("take")}});
        fn.code.back().args[0] = Arg::value(fn.values);
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_sample_take_rows";
        fn.code[0].args[0] = Arg::value(2);
        fn.code[0].args[2] = Arg::value(1);
        fn.code[0].args[4] = Arg::value(3); // take below uses another count
        fn.code.insert(fn.code.begin() + 1,
                       Instruction{Action::call,
                                   ++fn.values,
                                   "hp_borrow_take",
                                   {Arg::value(2), Arg::value(4), Arg{}, Arg::str("take")}});
        fn.code.insert(fn.code.end() - 1, Instruction{Action::call,
                                                      ++fn.values,
                                                      "hp_length",
                                                      {Arg{}, Arg::value(5), Arg{}, Arg::str("length")}});
        fn.code.back().args[0] = Arg::value(fn.values);
    });
    reject([](auto& fn, auto&) {
        fn.code[0].target = "hp_sample_reverse";
        fn.code[0].args[2] = Arg{}; // lost original extent
    });
    reject([](auto& fn, auto&) {
        fn.code.insert(fn.code.begin(), Instruction{Action::jump_if, 0, "arm", {Arg::value(3)}});
        fn.code.insert(fn.code.end() - 1, Instruction{Action::label, 0, "arm", {}});
    });
}
} // namespace
int main() try {
    branch_layout();
    transition_blocks();
    value_leaves();
    source_points();
    interval_preimages();
    affine_bounds();
    conditional_slots();
    shared_extent_checks();
    written_outputs();
    private_indexes();
    data_relocations();
    record_literals();
    shared_selections();
    storage_exits();
    vector_literals();
    vector_saves();
    profiles();
    scheduling();
    register_lifetimes();
    iteration_abi();
    byte_cells();
    recurrences();
    record_recurrences();
    word_maps();
    read_only_inputs();
    update_transfers();
    index_rules();
    column_rules();
    column_arithmetic();
    tail_returns();
    request_paths();
    immediate_requests();
    small_records();
    bit_preimages();
    byte_queries();
    integer_intervals();
    record_call_groups();
    bounded_part_offsets();
    selected_maps();
    byte_slices();
    choice_tables();
    node_views();
    extent_branches();
    spelling_branches();
    digit_checks();
    reduction_targets();
    binary_layouts();
    indexed_captures();
    system_imports();
    translations();
    projected_abi();
    graph();
    std::cout << "Hardware prerequisites, IR invariants and return register forwarding passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
