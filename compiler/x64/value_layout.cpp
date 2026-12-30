#include "x64/value_bits.hpp"
#include "x64/value_plan.hpp"
#include "x64/value_cases.hpp"
#include "x64/value_reads.hpp"
#include "x64/value_views.hpp"
#include "x64/value_decisions.hpp"
#include "common/request_checkpoint.hpp"
#include "common/recovery_cost.hpp"
#include "common/form_info.hpp"
#include "common/recurrence.hpp"
#include "common/byte_query.hpp"
#include "common/member_query.hpp"
#include "common/join_query.hpp"
#include "common/value_field.hpp"
#include "common/value_node.hpp"
#include "common/value_ordinal.hpp"

#include <algorithm>
#include <stdexcept>

namespace hap::x64::value_code {
namespace {
using namespace ir;
using K = Arg::Kind;
using Mode = Step::Mode;

// A proof refers to the representation on successful completion of
// the step. An operation that can return a vector supplies no scalar
// proof unless both of its arguments are already known scalars.
Tag literal(Word x) {
    using namespace rt::transient;
    if (x == yes || x == no)
        return Tag::flag;
    if ((x & mask) == number_tag)
        return Tag::integer;
    if ((x & mask) == byte_tag)
        return Tag::byte;
    if ((x & mask) == fixed_tag)
        return Tag::fixed;
    if ((x & mask) == index_tag)
        return Tag::index;
    if (x == nothing)
        return Tag::unit;
    return primitive_form(x) ? Tag::form : Tag::unknown;
}

// Carry a publication cost only for values with a known representation.
// Captures can hold an arbitrary local tree. A successful scalar operation,
// a mask and a pooled text, byte or primitive vector form cost one visit.
class RecoveryFacts {
    using Cost = rt::transient::RecoveryCost;
    std::vector<Cost> costs;
    std::map<std::string_view, Cost, std::less<>> descriptors;

    Cost read(const Arg& arg) const {
        if (arg.kind == K::value)
            return costs.at(arg.id());
        if (arg.kind == K::immediate && literal(arg.bits) != Tag::unknown)
            return Cost::leaf();
        if (arg.kind == K::address) {
            auto known = descriptors.find(arg.text);
            if (known != descriptors.end())
                return known->second;
        }
        return {};
    }

  public:
    explicit RecoveryFacts(size_t n) : costs(n) {}
    void define(Id id, Step& step, Tag tag) {
        if (step.mode == Mode::record) {
            auto result = Cost::leaf();
            for (size_t i = 0; i < step.literal; ++i)
                if (!result.include(read(step.member(i))))
                    return;
            step.recovery = result.packed();
            costs[id] = result;
        } else if (step.mode == Mode::alias) {
            // Alias substitution can replace a child id by its address.
            // A pooled record still charges every occurrence in its tree.
            const auto& arg = step.args[0];
            if (step.recovery && arg.kind == K::address) {
                costs[id] = Cost::read(step.recovery);
                descriptors.try_emplace(arg.text, costs[id]);
            } else
                costs[id] = read(arg);
        } else if ((tag != Tag::unknown && tag != Tag::form) || step.helper == "hp_local_literal" ||
                   (step.mode == Mode::constant && tag == Tag::form))
            costs[id] = Cost::leaf();
    }
};

uint8_t comparison(std::string_view op, Tag a, Tag b) {
    if (a == Tag::unknown || b == Tag::unknown || a == Tag::mask || b == Tag::mask)
        return 0;
    if (op == "hp_local_same")
        return 0x84;
    if (op == "hp_local_different")
        return 0x85;
    if (a != b || a == Tag::form || a == Tag::index || a == Tag::unit)
        return 0;
    if (op == "hp_local_equal")
        return 0x84;
    if (op == "hp_local_ne")
        return 0x85;
    if (a == Tag::flag)
        return 0;
    if (op == "hp_local_lt")
        return 0x8c;
    if (op == "hp_local_ge")
        return 0x8d;
    if (op == "hp_local_le")
        return 0x8e;
    if (op == "hp_local_gt")
        return 0x8f;
    return 0;
}

uint8_t numeric_tag(Tag tag) {
    using namespace rt::transient;
    switch (tag) {
    case Tag::integer:
        return number_tag;
    case Tag::fixed:
        return fixed_tag;
    case Tag::byte:
        return byte_tag;
    default:
        return 0;
    }
}

bool arithmetic(std::string_view op) {
    return op == "hp_local_add" || op == "hp_local_sub" || op == "hp_local_mul" || op == "hp_local_min" ||
           op == "hp_local_max";
}

// hp_local_reduce only returns an immediate for these successful
// reductions. A scan can return a vector even when the input is empty.
Tag reduction(const Arg& layout) {
    if (layout.kind != K::immediate)
        return Tag::unknown;
    const auto shape = RecurrenceShape::read(static_cast<unsigned>(layout.bits));
    if (shape.scan || shape.mapping() || shape.countdown || shape.input != Scalar::u8)
        return Tag::unknown;
    if (shape.state == Scalar::u8)
        return Tag::byte;
    return shape.state == Scalar::i64 ? Tag::fixed : Tag::unknown;
}

// The query always compares the input against the threshold, even if
// selection reversed the source operands. Both words are zero extended.
uint8_t byte_condition(const Arg& layout) {
    if (layout.kind != K::immediate)
        return 0;
    const auto query = ByteQuery::read(layout.bits);
    constexpr uint8_t cc[]{0x84, 0x85, 0x82, 0x86, 0x87, 0x83};
    return query.valid() && query.use == ByteUse::flags ? cc[unsigned(query.test)] : 0;
}

Guarded guarded(const Step& step, Tag left, Tag right) {
    using namespace rt::transient;
    // The slow block can load code addresses, descriptors and scratch.
    // Every SSA operand has to be in RCX or RDX before a guard runs.
    if (step.continuation ||
        std::any_of(step.args.begin() + 2, step.args.end(), [](const Arg& a) { return a.kind == K::value; }))
        return {};
    auto& op = step.helper;
    if (op == "hp_local_mapped_stream" && step.args[2].kind == K::address && !step.args[2].bits)
        return {Guarded::mapped_stream};
    if (op == "hp_local_choices" && left == Tag::unknown && short_choices(step))
        return {Guarded::choices, 0, static_cast<uint8_t>(Layout::text), 0x84};
    if (op == "hp_local_decode_digits" && step.args[2].kind == K::immediate && step.args[2].bits >= 2 &&
        step.args[2].bits <= 256) {
        const auto& offset = step.args[1];
        if (offset.kind == K::null || (offset.kind == K::immediate && (offset.bits & mask) == byte_tag &&
                                       offset.bits <= byte_word(255)))
            return {Guarded::digits};
    }
    if (step.guarded.kind == Guarded::literal_element && op == "hp_local_select" &&
        step.args[0].kind == K::address && step.args[0].bits == object_tag) {
        auto read = step.guarded;
        switch (right) {
        case Tag::integer:
            read.condition = number_tag;
            break;
        case Tag::fixed:
            read.condition = fixed_tag;
            break;
        case Tag::byte:
            read.condition = byte_tag;
            break;
        case Tag::index:
            read.condition = index_tag;
            break;
        case Tag::unknown:
            break;
        default:
            return {};
        }
        return read;
    }
    if (step.guarded.kind == Guarded::spelling && step.args[1].kind == K::address &&
        step.args[1].bits == object_tag && left == Tag::unknown)
        return step.guarded;
    if ((op == "hp_local_field" || op == "hp_local_has" || op == "hp_local_optional") &&
        step.args[1].kind == K::immediate) {
        const auto code = step.args[1].bits;
        if (!(code & full_name))
            return {Guarded::field};
        const auto length = field_size(code);
        if (length >= 8 && length <= 32 && step.args[2].kind == K::string &&
            step.args[2].text.size() == length)
            return {Guarded::field, static_cast<uint8_t>(length)};
    }
    if (op == "hp_local_dynamic_field")
        return {Guarded::projection};
    if (op == "hp_local_select" && (right == Tag::integer || right == Tag::fixed || right == Tag::byte) &&
        (step.args[2].kind == K::null || (step.args[2].kind == K::string && step.args[2].text.empty())))
        return {Guarded::element};
    if (op == "hp_local_length")
        return {Guarded::size};
    if (op == "hp_local_shape_rank")
        return {Guarded::rank};
    if (op == "hp_local_axis_count")
        return {Guarded::axis_count};
    if (op == "hp_local_shape_item" && step.args[0].kind == K::immediate) {
        int64_t ordinal;
        if (bracket_ordinal(step.args[0].bits, ordinal)) {
            if (ordinal == 0)
                return {Guarded::size};
            if (ordinal == -1)
                return {Guarded::size, 1}; // last equals leading only for vectors
        }
    }
    if (op == "hp_local_utf8_length")
        return {Guarded::utf8_length};
    if (op == "hp_local_check" && step.args[1].kind == K::immediate) {
        auto form = step.args[1].bits;
        if (form == form_word(rt::Kind::integer))
            return {Guarded::scalar_check, 1, number_tag};
        if (form == form_word(rt::Kind::i64))
            return {Guarded::scalar_check, 1, fixed_tag};
        if (form == form_word(rt::Kind::u8))
            return {Guarded::scalar_check, 1, byte_tag};
    }
    if (op == "hp_local_field_count")
        return {Guarded::count};
    if (op == "hp_local_open")
        return {Guarded::open};
    if (op == "hp_local_empty_guard" && step.args[2].kind == K::immediate)
        return {Guarded::empty};
    if (op == "hp_local_byte_scalar")
        return {Guarded::scalar_check, 1, byte_tag};
    if (op == "hp_local_byte_query" && left == Tag::byte)
        if (const auto cc = byte_condition(step.args[4]))
            return {Guarded::byte_query, 2, static_cast<uint8_t>(byte_tag), cc};
    auto flags = [](Tag tag) { return tag == Tag::flag || tag == Tag::mask; };
    if ((op == "hp_local_not" && right == Tag::mask) ||
        ((op == "hp_local_or" || op == "hp_local_and") && flags(left) && flags(right)))
        return {Guarded::logical};
    // A mask proof above needs only the descriptor bit. Otherwise
    // require a complete flag word for each unproved input.
    if (op == "hp_local_not" && right == Tag::unknown)
        return {Guarded::logical, CallInfo::second};
    if ((op == "hp_local_or" || op == "hp_local_and") && (left == Tag::unknown || flags(left)) &&
        (right == Tag::unknown || flags(right))) {
        const auto inputs =
            (left == Tag::flag ? 0 : CallInfo::first) | (right == Tag::flag ? 0 : CallInfo::second);
        return {Guarded::logical, static_cast<uint8_t>(inputs)};
    }
    // With no representation proof, test both compact primitive tags
    // together. The original result contract still applies on a miss.
    if (left == Tag::unknown && right == Tag::unknown) {
        if (auto cc = comparison(op, Tag::integer, Tag::integer)) {
            const bool scalar = op == "hp_local_same" || op == "hp_local_different";
            return {scalar ? Guarded::identity : Guarded::compare, 0, 0, cc};
        }
        if (arithmetic(op))
            return {Guarded::arithmetic};
        return {};
    }
    // Exactly one operand has a proved immediate representation.
    if (left != Tag::unknown && right != Tag::unknown)
        return {};
    uint8_t input = left == Tag::unknown ? 1 : 2;
    auto known = input == 1 ? right : left;
    if (known == Tag::mask)
        return {};
    if (op == "hp_local_same" || op == "hp_local_different")
        return {Guarded::identity, input, 0, static_cast<uint8_t>(op == "hp_local_same" ? 0x84 : 0x85)};
    const auto tag = numeric_tag(known);
    if (!tag)
        return {};
    if (auto cc = comparison(op, known, known))
        return {Guarded::compare, input, tag, cc};
    if (arithmetic(op) || (known == Tag::byte && byte_logic(op) != ByteLogic::none))
        return {Guarded::arithmetic, input, tag};
    return {};
}

Tag representation(const Arg& x, const std::vector<Tag>& tags) {
    return x.kind == K::value ? tags.at(x.id()) : x.kind == K::immediate ? literal(x.bits) : Tag::unknown;
}

Tag specialize(Step& step, const std::vector<Tag>& tags) {
    auto tag = [&](const Arg& x) { return representation(x, tags); };
    if (step.entry != Step::Entry::dispatch || step.mode == Mode::join)
        return step.output.tag;
    if (step.mode == Mode::gather && step.helper == "hp_local_join_query") {
        // The helper declines elementwise byte comparisons. A successful
        // comparison or empty test therefore always returns one flag.
        using rt::transient::JoinQuery;
        auto query = static_cast<JoinQuery>(step.args[1].text.at(step.args[2].bits));
        return query == JoinQuery::count || query == JoinQuery::utf8 ? Tag::integer : Tag::flag;
    }
    if (step.mode == Mode::byte_test)
        return Tag::flag;
    if (step.mode == Mode::offset)
        return step.literal ? Tag::unknown : Tag::integer;
    if (step.mode == Mode::constant)
        return literal(step.literal);
    if (step.mode == Mode::alias)
        return tag(step.args[0]);
    if (step.mode != Mode::invoke)
        return Tag::unknown;
    if (step.guarded.kind == Guarded::byte_slice) {
        // The slow helper handles both compact and owned values.
        if (step.args[1].kind != K::address || step.args[1].bits != rt::transient::object_tag)
            step.guarded = {};
        return Tag::flag;
    }
    if (step.guarded.kind == Guarded::interval) {
        // A known signed representation needs only the subtraction
        // and unsigned comparison. Index words have two distinct widths.
        auto input = tag(step.args[0]);
        step.guarded.operand =
            (input == Tag::integer || input == Tag::fixed) && numeric_tag(input) == step.guarded.tag;
        return Tag::flag;
    }
    // A fused query returns either the original flag or the decoded
    // integer. Only the matching private consumer sees the mixed word.
    if (step.guarded.kind == Guarded::digit_query)
        return Tag::unknown;
    if (step.guarded.kind == Guarded::checked_digits)
        return Tag::integer;
    const auto& op = step.helper;
    auto a = tag(step.args[0]), b = tag(step.args[1]);
    // Both paths use the same predicate. The kernel's placeholder
    // threshold must never become an inline scalar comparison.
    if (step.byte_filter && op == "hp_local_byte_query" && step.args[4].kind == K::immediate &&
        ByteQuery::read(step.args[4].bits).use == ByteUse::flags) {
        if (b == Tag::byte) {
            step.mode = Mode::byte_test;
            step.condition = 0x82;
            step.args = {step.args[1]};
            step.helper.clear();
            return Tag::flag;
        }
        step.guarded = {Guarded::byte_query, 2, static_cast<uint8_t>(rt::transient::byte_tag), 0x82};
        return Tag::mask;
    }
    if (op == "hp_local_byte_scalar" && a == Tag::byte) {
        step.mode = Mode::alias;
        step.helper.clear();
        return Tag::byte;
    }
    if (op == "hp_local_byte_query" && a == Tag::byte && b == Tag::byte)
        if (auto condition = byte_condition(step.args[4])) {
            step.mode = Mode::scalar;
            step.condition = condition;
            std::swap(step.args[0], step.args[1]);
            return Tag::flag;
        }
    if (op == "hp_local_assert" && a == Tag::flag) {
        step.mode = Mode::assert_true;
        return Tag::unit;
    }
    if (op == "hp_local_guard" && a == Tag::flag) {
        step.mode = Mode::alias;
        step.helper.clear();
        return Tag::flag;
    }
    if (op == "hp_local_guard" && a == Tag::mask) {
        step.mode = Mode::scalar;
        return Tag::flag;
    }
    if (auto condition = comparison(op, a, b)) {
        step.mode = Mode::scalar;
        step.condition = condition;
        return Tag::flag;
    }
    if ((op == "hp_local_not" && b == Tag::flag) ||
        ((op == "hp_local_and" || op == "hp_local_or") && a == Tag::flag && b == Tag::flag)) {
        step.mode = Mode::scalar;
        return Tag::flag;
    }
    if (a == b && numeric_tag(a) &&
        (arithmetic(op) || (a == Tag::byte && byte_logic(op) != ByteLogic::none))) {
        step.mode = Mode::scalar;
        step.literal = numeric_tag(a);
        return a;
    }
    if (op == "hp_local_reduce")
        return reduction(step.args[5]);
    step.guarded = guarded(step, a, b);
    if (op == "hp_local_shape_item" && step.guarded.kind == Guarded::size)
        return Tag::integer;
    // Only a proved ordinal has a scalar result on the cold path.
    // Unknown keys can still denote a mask, gather or type query.
    if (step.guarded.kind == Guarded::literal_element && step.guarded.condition) {
        using rt::transient::Layout;
        switch (static_cast<Layout>(step.guarded.tag)) {
        case Layout::flags:
            return Tag::flag;
        case Layout::indices:
            return Tag::index;
        case Layout::integers:
            return Tag::integer;
        case Layout::bytes:
            return Tag::byte;
        default:
            break;
        }
    }
    if (op == "hp_local_form_part" && step.args[2].kind == K::immediate) {
        auto part = static_cast<FormPart>(step.args[2].bits);
        if (part == FormPart::form)
            return Tag::flag;
        if (part == FormPart::rank)
            return Tag::integer;
    }
    if (op == "hp_local_member_query") {
        switch (MemberQuery::read(step.args[2].bits).use) {
        case MemberUse::all:
        case MemberUse::any:
        case MemberUse::odd:
            return Tag::flag;
        case MemberUse::count:
            return Tag::integer;
        default:
            return Tag::unknown;
        }
    }
    if ((op == "hp_local_byte_query" || op == "hp_local_byte_reduce") && step.args[4].kind == K::immediate) {
        switch (ByteQuery::read(step.args[4].bits).use) {
        case ByteUse::flags:
            return Tag::mask;
        case ByteUse::all:
        case ByteUse::any:
        case ByteUse::odd:
            return Tag::flag;
        case ByteUse::count:
            return Tag::integer;
        default:
            return Tag::unknown;
        }
    }
    if (op == "hp_local_or" && (a == Tag::flag || b == Tag::flag))
        return Tag::flag;
    if (op == "hp_local_type")
        return b == Tag::unknown ? Tag::unknown : Tag::form;
    return step.call.result;
}

// Meet the representations of every incoming result. Only exact
// scalar tags can feed unchecked scalar operations in the caller.
struct ScalarResult {
    Tag tag = Tag::unknown;
    bool seen = false;

    void include(Tag next) {
        if (next == Tag::mask || next == Tag::form || (seen && tag != next))
            next = Tag::unknown;
        tag = next;
        seen = true;
    }
};

// A frame can avoid even saving the cursor if no instruction can
// change it, including a primitive's slow path or a failed call.
// Captured calls have a second, dynamic path with arbitrary allocation.
bool untouched(const Step& step) {
    if (step.continuation || step.moves_arguments())
        return false;
    switch (step.mode) {
    case Mode::gather:
        return step.helper == "hp_local_join_query";
    case Mode::record:
        return false;
    case Mode::guarded_env:
        // The slow selector only reads the captured words. The only
        // form helper used here asks is_form(), which creates no view.
        return true;
    case Mode::invoke:
        if (step.entry == Step::Entry::closed)
            return step.output.storage == ReturnStorage::unchanged;
        return step.entry == Step::Entry::dispatch && !(step.call.inputs & CallInfo::space);
    case Mode::constant:
    case Mode::vector_literal:
    case Mode::alias:
    case Mode::capture:
    case Mode::decline:
    case Mode::branch:
    case Mode::skip:
    case Mode::scalar:
    case Mode::byte_test:
    case Mode::join:
    case Mode::self:
    case Mode::budget:
    case Mode::offset:
    case Mode::partition:
    case Mode::assert_true:
        return true;
    }
    return false;
}

ReturnInfo returns(const Function& fn, const Steps& steps, const std::vector<Tag>& tags) {
    std::vector<bool> built(tags.size());
    ScalarResult scalar;
    auto storage = ReturnStorage::reset;
    bool pooled = false;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& op = fn.code[i];
        const auto& step = steps[i];
        if (op.action == Action::call) {
            if (op.result &&
                (step.mode == Mode::invoke || step.mode == Mode::gather || step.mode == Mode::record))
                built.at(op.result) =
                    step.helper == "hp_local_fields" || step.helper.starts_with("hp_local_fields_");
            continue;
        }
        const bool conditional = op.action == Action::exit_if || op.action == Action::exit_unless;
        if (!conditional && (op.action != Action::finish || !op.target.empty()))
            continue;
        const auto& result = step.args[conditional ? 1 : 0];
        const auto tag = representation(result, tags);
        scalar.include(tag);
        if (result.kind == K::immediate && (result.bits & rt::transient::mask) != rt::transient::object_tag)
            continue;
        // Addresses of immutable objects refer to the linked image.
        // They predate every call but have the same tag as fresh records.
        if (result.kind == K::address && result.bits <= UINT32_MAX &&
            (result.bits & rt::transient::mask) == rt::transient::object_tag) {
            pooled = true;
            continue;
        }
        if (result.kind == K::value && built.at(result.id())) {
            if (storage == ReturnStorage::reset)
                storage = ReturnStorage::records;
        } else if (tag == Tag::unknown || tag == Tag::mask || tag == Tag::form)
            storage = ReturnStorage::inspect;
    }
    if (std::ranges::all_of(steps, untouched))
        storage = ReturnStorage::unchanged;
    else if (pooled && storage == ReturnStorage::records)
        storage = ReturnStorage::mixed_records;
    return {storage, scalar.tag};
}

bool immediate_consumer(const Instruction& op) {
    // Recursion reloads both operands after the call. A conditional
    // return can read its result after loading its condition into RAX.
    return op.target != "hp_recur" && op.action != Action::exit_if && op.action != Action::exit_unless &&
           op.action != Action::label;
}
} // namespace

Homes assign(const Function& fn, Steps& steps) {
    const auto limit = fn.values + 1;
    std::vector<Arg> replacement(limit);
    std::vector<Tag> tags(limit);
    RecoveryFacts recovery(limit);
    ViewFacts views(limit);
    std::vector<size_t> last(limit);
    std::vector<bool> saved(limit), possible_carry(limit);

    // Groups and checkpoints read their inputs by slot even if a use
    // elsewhere can use an immediate or a different value instead.
    for (size_t i = 0; i < steps.size(); ++i) {
        if (steps[i].continuation) {
            // The first byte records original arguments separately
            // from the live temporary slots that follow the count.
            auto mask = static_cast<uint8_t>(steps[i].continuation->inputs.at(CheckpointMask::flags));
            if (mask & CheckpointMask::left)
                saved.at(2) = true;
            if (mask & CheckpointMask::right)
                saved.at(3) = true;
        }
        for (auto input : steps[i].inputs()) {
            auto id = static_cast<uint8_t>(input);
            saved.at(id) = true;
            last.at(id) = i;
        }
    }

    Homes homes;
    AvailableReads reads;
    // Inlined returns use a private label, followed by one join.
    // Read the final operands here, after record projection and aliases.
    std::map<std::string_view, ScalarResult> joins;
    homes.slot.resize(limit);
    homes.capture.assign(limit, -1);
    for (unsigned id = 0; id < 4; ++id)
        homes.slot[id] = id;

    for (size_t i = 0; i < steps.size(); ++i) {
        auto& step = steps[i];
        const auto id = fn.code[i].result;
        auto& x = step.args[0];
        reads.control(i, fn.code[i], step);
        if (step.mode == Mode::invoke || step.mode == Mode::gather)
            step.call = call_info(step.helper);
        for (auto& arg : step.args)
            if (arg.kind == K::value && replacement.at(arg.id()).kind != K::null)
                arg = replacement[arg.id()];
        const auto& op = fn.code[i];
        if (op.action == Action::finish && !op.target.empty())
            joins[op.target].include(representation(x, tags));
        if (step.mode == Mode::join && i && fn.code[i - 1].action == Action::label) {
            auto joined = joins.find(fn.code[i - 1].target);
            if (joined != joins.end())
                step.output.tag = joined->second.tag;
        }
        if (id) {
            if (auto prior = saved[id] ? ir::Id{} : reads.binding(i, id, step)) {
                replacement[id] = Arg::value(prior);
                ++homes.bindings;
            }
            if (reads.reuse(i, id, step))
                ++homes.reused;
            tags[id] = specialize(step, tags);
            views.define(id, step);
            recovery.define(id, step, tags[id]);
            // Arithmetic may produce an index or integer vector, but
            // never a movable view or record. The ordinary repeat check
            // still retains *all* younger arguments, including vectors.
            if (tags[id] == Tag::unknown && step.mode != Mode::capture && step.mode != Mode::self &&
                step.mode != Mode::constant && !arithmetic(step.helper))
                possible_carry[id] = true;
            if (step.mode == Mode::constant)
                replacement[id] = Arg::imm(step.literal);
            if (step.mode == Mode::alias)
                replacement[id] = x;
            if (!saved[id] && replacement[id].kind != K::null && !step.frame_read()) {
                step.mode = Mode::skip;
                ++homes.elided;
                continue;
            }
        }
        reads.depth(i, step);
        reads.selection(step, homes);
        if (step.helper == "hp_local_repeat") {
            auto candidate = [&](const Arg& x) { return x.kind == K::value && possible_carry.at(x.id()); };
            if (candidate(step.args[1]) || candidate(step.args[2]))
                step.helper = "hp_local_carry";
            else
                step.args[5] = {};
        }
        for (const auto& arg : step.args)
            if (arg.kind == K::value)
                last.at(arg.id()) = std::max(last[arg.id()], i);
    }

    // The verified graph has only forward branches. A linear interval
    // may keep a slot longer than necessary across two arms but never
    // reuses it before the last possible read. Calls consume all inputs
    // before writing the result, including when saving a continuation.
    unsigned calls = 0, reads_env = 0;
    for (size_t i = 0; i < steps.size(); ++i) {
        auto& step = steps[i];
        const auto id = fn.code[i].result;
        if (step.entry != Step::Entry::dispatch)
            homes.keep_space = true;
        if (step.frame_read() || step.mode == Mode::record ||
            (step.guarded.kind == Guarded::none && (step.mode == Mode::invoke || step.mode == Mode::gather) &&
             (step.call.inputs & CallInfo::space)))
            ++calls;
        if (step.payload && last.at(step.payload))
            homes.slot[step.payload] = step.payload;
        if (!id || step.mode == Mode::skip)
            continue;
        if (step.mode == Mode::capture && step.args[0].kind == K::value && step.args[0].id() == 1) {
            // Reload immutable captures at the consumer, including on
            // paths that run after a request. Do not retain a borrowed
            // value in a second stack slot for the full lexical scope.
            if (last[id])
                ++reads_env;
            if (!saved[id]) {
                if (last[id]) {
                    homes.capture[id] = static_cast<int>(step.literal);
                    ++homes.direct;
                }
                step.mode = Mode::skip;
                ++homes.elided;
                continue;
            }
        }
        if (test_only(fn, steps, i, last, saved))
            continue;
        if (last[id])
            homes.slot[id] = id;
    }

    // Only emitted instructions can displace the current RAX result.
    // Wait until captures, aliases and tests have their final modes.
    // A captured call can reload the same input after a child declined,
    // and a checkpoint needs a durable copy even for a single consumer.
    size_t next = steps.size();
    for (size_t i = steps.size(); i-- > 0;) {
        if (steps[i].mode == Mode::skip)
            continue;
        const auto id = fn.code[i].result;
        if (id && homes.slot[id] && !saved[id] && next < steps.size() && last[id] == next &&
            steps[next].entry != Step::Entry::captured && immediate_consumer(fn.code[next])) {
            homes.slot[id] = 0;
            if (next != i + 1)
                ++homes.forwarded;
        }
        next = i;
    }
    // Save a nonvolatile register only when repeated loads are likely
    // to repay the entry/exit pair. Short wrappers keep the normal frame.
    homes.output = returns(fn, steps, tags);
    homes.keep_env = reads_env >= 4;
    homes.keep_space |= calls >= 6;
    place_values(fn, steps, last, saved, homes);
    return homes;
}
} // namespace hap::x64::value_code
