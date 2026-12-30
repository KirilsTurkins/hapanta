#include "x64/byte_class.hpp"
#include "x64/value_bits.hpp"
#include "x64/value_plan.hpp"
#include "ir/byte_set.hpp"
#include "common/byte_text.hpp"

#include <algorithm>

#include <optional>

namespace hap::x64::value_code {
namespace {
using namespace ir;
using K = Arg::Kind;
using Mode = Step::Mode;
using Truth = ByteSet;

// Examine the attainable results of x & keep in cyclic order.
// Gaps from ignored bits need no tests. Verify the proposed formula
// against the complete truth table, including a run across 255.
std::optional<ByteClass> interval(const Truth& truth, uint8_t keep) {
    unsigned previous = keep, first = 256, stop = 256;
    for (unsigned x = 0; x < 256; ++x) {
        if ((x & keep) != x)
            continue;
        if (truth[x] && !truth[previous]) {
            if (first != 256)
                return {};
            first = x;
        }
        if (!truth[x] && truth[previous])
            stop = previous;
        previous = x;
    }
    if (first == 256 || stop == 256)
        return {};
    ByteClass result{keep, static_cast<uint8_t>(first), static_cast<uint8_t>(stop - first + 1)};
    for (unsigned x = 0; x < 256; ++x) {
        if (truth[x] != (static_cast<uint8_t>((x & keep) - first) < result.length))
            return {};
    }
    return result;
}

std::optional<ByteClass> classify(const Truth& truth) {
    if (auto simple = interval(truth, 255))
        return simple;
    unsigned keep = 0;
    for (unsigned bit = 1; bit < 256; bit <<= 1)
        for (unsigned x = 0; x < 256; ++x)
            if (truth[x] != truth[x ^ bit]) {
                keep |= bit;
                break;
            }
    if (!keep || keep == 255)
        return {};
    return interval(truth, static_cast<uint8_t>(keep));
}

ByteBitmap bitmap(const Truth& truth) {
    ByteBitmap bits{};
    for (unsigned x = 0; x < truth.size(); ++x)
        if (truth[x])
            bits[x / 8] |= static_cast<uint8_t>(1u << (x % 8));
    return bits;
}

ByteFilter kernel(const Truth& truth) {
    if (auto range = classify(truth))
        return {*range};
    return {bitmap(truth)};
}

// Collect only single-use Boolean expressions over the very same byte
// input. A user of an intermediate mask, even a recovery entry, forbids
// removing that mask. No call, selection boundary or branch can move.
struct Filter {
    ByteClasses& classes;
    const Function& fn;
    Steps& steps;
    std::span<const size_t> definitions, region;
    std::span<const unsigned> uses;
    size_t consumer;
    std::vector<size_t> covered;
    Id data = 0;
    unsigned comparisons = 0;
    bool membership = false;
    const ByteMap* predicate = nullptr;
    size_t mapped = 0;

    bool transformed = false;

    std::optional<uint8_t> level(const Arg& arg, size_t before) const {
        using namespace rt::transient;
        Word word = 0;
        if (arg.kind == K::immediate)
            word = arg.bits;
        else if (arg.kind == K::value && definitions[arg.id()] < before) {
            const auto& value = steps[definitions[arg.id()]];
            if (value.mode == Mode::constant)
                word = value.literal;
        }
        if ((word & mask) != byte_tag)
            return {};
        return static_cast<uint8_t>(word >> 3);
    }

    // Collapse only private constant bit operations on the path into a
    // comparison. Never remove an operation used by another field, a
    // different branch or the ordinary request recovery suffix.
    std::optional<Truth> preimage(Id id, size_t before, const Truth& set) {
        ByteTransform transform;
        const auto start = covered.size();
        for (unsigned n = 0; n < 8 && uses[id] == 1; ++n) {
            const auto i = definitions[id];
            if (i >= before || region[i] != region[consumer])
                break;
            const auto& step = steps[i];
            const auto op = byte_logic(step.helper);
            if (step.mode != Mode::invoke || op == ByteLogic::none || step.continuation)
                break;
            unsigned input = 0;
            auto constant = level(step.args[1], i);
            if (!constant) {
                input = 1;
                constant = level(step.args[0], i);
            }
            if (!constant || step.args[input].kind != K::value)
                break;
            transform.prepend(op, *constant);
            covered.push_back(i);
            before = i;
            id = step.args[input].id();
        }
        if (data && data != id)
            return {};
        data = id;
        if (covered.size() == start)
            return set;
        transformed = true;
        return transform.preimage(set);
    }

    std::optional<Truth> comparison(size_t i, ByteQuery query) {
        const auto& step = steps[i];
        if (!query.valid() || step.byte_filter || step.args[1].kind != K::value)
            return {};
        const auto threshold = level(step.args[0], i);
        if (!threshold)
            return {};
        ++comparisons;
        return preimage(step.args[1].id(), i, byte_test(query.test, *threshold));
    }

    // The selection pass may already have absorbed a count, search,
    // reduction or gather. Keep its descriptor and output contract,
    // replacing just the input transform and the matching kernel.
    bool rebind() {
        auto& step = steps[consumer];
        const auto& layout = fn.code[consumer].args[4];
        if (step.mode != Mode::invoke || layout.kind != K::immediate)
            return false;
        const auto query = ByteQuery::read(layout.bits);
        if (query.use == ByteUse::flags)
            return false;
        auto truth = comparison(consumer, query);
        if (!truth || !transformed || !consecutive(covered.back()))
            return false;
        remove_inputs();
        step.byte_filter = classes.remember(kernel(*truth));
        step.args[0] = Arg::imm(rt::transient::byte_word(0));
        step.args[1] = Arg::value(data);
        step.args[2] = Arg::addr(classes.intern(*step.byte_filter));
        return true;
    }

    std::optional<Truth> collect(const Arg& input, unsigned depth = 0) {
        if (input.kind != K::value || depth > 8 || uses[input.id()] != 1)
            return {};
        const auto i = definitions[input.id()];
        if (i >= consumer || region[i] != region[consumer])
            return {};
        return expression(i, depth);
    }

    std::optional<Truth> expression(size_t i, unsigned depth) {
        const auto& step = steps[i];
        if (step.mode != Mode::invoke)
            return {};
        covered.push_back(i);
        if (step.helper == "hp_local_not") {
            auto operand = collect(step.args[1], depth + 1);
            if (!operand)
                return {};
            return ~*operand;
        }
        if (step.helper == "hp_local_or" || step.helper == "hp_local_and") {
            auto a = collect(step.args[0], depth + 1);
            auto b = collect(step.args[1], depth + 1);
            if (!a || !b)
                return {};
            return step.helper == "hp_local_or" ? *a | *b : *a & *b;
        }
        // A proven, total u8 predicate has one exact outcome for each
        // byte. The live rule and input shape are checked at the call.
        if (step.helper == "hp_local_dynamic" && step.entry == Step::Entry::dispatch) {
            if (predicate || step.args[1].kind != K::null || step.args[2].kind != K::value ||
                (data && data != step.args[2].id()))
                return {};
            auto call = fn.direct_calls.find(fn.code[i].result);
            if (call == fn.direct_calls.end())
                return {};
            predicate = classes.mapping(call->second, ByteMode::predicate);
            if (!predicate)
                return {};
            mapped = i;
            data = step.args[2].id();
            Truth out;
            for (size_t j = 0; j < out.size(); ++j)
                out[j] = predicate->table[j] != 0;
            return out;
        }
        if (step.helper == "hp_local_member") {
            if (step.args[0].kind != K::value || step.args[1].kind != K::value)
                return {};
            auto at = definitions[step.args[1].id()];
            if (at >= i)
                return {};
            const auto& keys = steps[at];
            if (keys.helper != "hp_local_literal" || keys.args[2].kind != K::immediate ||
                keys.args[2].bits != 1 || keys.args[0].text.size() > 4096)
                return {};
            membership = true;
            return preimage(step.args[0].id(), i, byte_members(keys.args[0].text));
        }
        if (step.helper != "hp_local_byte_query" || step.args[4].kind != K::immediate)
            return {};
        const auto query = ByteQuery::read(step.args[4].bits);
        if (query.use != ByteUse::flags)
            return {};
        return comparison(i, query);
    }

    bool consecutive(size_t first) const {
        for (auto k = first + 1; k < consumer; ++k) {
            const auto& mid = steps[k];
            if (mid.mode == Mode::constant || mid.mode == Mode::capture || mid.mode == Mode::skip ||
                mid.mode == Mode::alias || mid.helper == "hp_local_literal" ||
                std::ranges::find(covered, k) != covered.end())
                continue;
            return false;
        }
        return true;
    }

    void remove_inputs() {
        for (auto i : covered) {
            const auto& op = steps[i];
            if (op.helper == "hp_local_member" && uses[op.args[1].id()] == 1) {
                auto& keys = steps[definitions[op.args[1].id()]];
                keys = Step{};
                keys.mode = Mode::skip;
            }
            steps[i] = Step{};
            steps[i].mode = Mode::skip;
        }
    }

    // Only the private subexpressions need exactly one use. The resulting
    // array can have many observers, including recovery checkpoints.
    bool dense() {
        auto truth = expression(consumer, 0);
        if (!truth || predicate || (!transformed && !membership && comparisons < 2) ||
            !consecutive(*std::min_element(covered.begin(), covered.end())))
            return false;
        remove_inputs();
        auto& output = steps[consumer];
        output.mode = Mode::invoke;
        output.helper = "hp_local_byte_query";
        output.byte_filter = classes.remember(kernel(*truth));
        const ByteQuery descriptor{BytePredicate::equal, ByteUse::flags, false, false};
        output.args = {Arg::imm(rt::transient::byte_word(0)), Arg::value(data),
                       Arg::addr(classes.intern(*output.byte_filter, true)), Arg{},
                       Arg::imm(descriptor.encode())};
        return true;
    }

    // A guard must produce a scalar. Verify the input once at its first
    // use, then decide the complete expression over the 256 byte values.
    // Preserve all intermediate masks if another observer can see one.
    bool decision() {
        auto truth = collect(steps[consumer].args[0]);
        if (!truth || predicate || (!transformed && !membership && comparisons < 2))
            return false;
        const auto first = *std::min_element(covered.begin(), covered.end());
        if (!consecutive(first))
            return false;
        remove_inputs();
        auto& byte = steps[first];
        byte.mode = Mode::invoke;
        byte.helper = "hp_local_byte_scalar";
        byte.args = {Arg::value(data)};
        auto& test = steps[consumer];
        test = Step{};
        test.mode = Mode::byte_test;
        test.condition = 0x82; // JB after CMP or carry set after BT
        test.args[0] = Arg::value(fn.code[first].result);
        test.byte_filter = classes.remember(kernel(*truth));
        return true;
    }

    bool lower(ByteUse use, bool typed) {
        auto& step = steps[consumer];
        auto truth = collect(step.args[1]);
        if (!truth || (!predicate && !transformed && !membership && comparisons < 2))
            return false;

        // The reduction, enumeration and selection entries all require
        // the same bounded positional byte span. A consecutive local
        // expression needs only that final check. Keep an earlier check
        // across other producers and always validate a mapped callable.
        const auto first = *std::min_element(covered.begin(), covered.end());
        const bool adjacent = consecutive(first);
        if ((predicate && first != mapped) || (transformed && !adjacent))
            return false;
        const auto verb = predicate ? steps[first].args[0] : Arg{};
        const bool separate = predicate || !adjacent;
        auto stream = Arg::value(separate ? fn.code[first].result : data);
        auto dummy = Arg::imm(rt::transient::byte_word(0));
        const bool select = step.helper == "hp_local_select";
        auto target = (typed || select) ? step.args[0] : Arg{};
        remove_inputs();
        if (separate) {
            auto& check = steps[first];
            check.mode = Mode::invoke;
            if (predicate) {
                check.helper = "hp_local_mapped_stream";
                check.args = {verb, Arg::value(data), Arg::addr(predicate->symbol)};
            } else {
                check.helper = "hp_local_byte_stream";
                check.args = {Arg::value(data), dummy};
            }
        }

        // The compiled kernel includes the predicate. The standard
        // enumeration and reduction path still owns block lengths,
        // output types, capacity checks and the empty-input identities.
        if (select) {
            step.helper = "hp_local_byte_select";
            step.args = {dummy, stream, Arg::addr(classes.intern(kernel(*truth))), Arg{}, target};
            return true;
        }
        const ByteQuery descriptor{BytePredicate::equal, use, false, false};
        step.helper = typed ? "hp_local_byte_positions" : "hp_local_byte_query";
        step.byte_filter = classes.remember(kernel(*truth));
        step.args = {
            dummy, stream, Arg::addr(classes.intern(*step.byte_filter)), Arg{}, Arg::imm(descriptor.encode()),
            target};
        return true;
    }
};

bool unlabelled(const Step& step) {
    const auto& axis = step.args[2];
    return axis.kind == K::null || (axis.kind == K::string && axis.text.empty());
}

// Only u32 can represent every possible position on this path. A
// dynamic or narrower target must retain its own conversion checks.
bool position_user(Steps& steps, std::span<const size_t> definitions, std::span<const unsigned> uses,
                   size_t i) {
    auto& user = steps[i];
    const auto& key = user.args[1];
    if (key.kind != K::value || uses[key.id()] != 1 || definitions[key.id()] >= i)
        return false;
    const auto at = definitions[key.id()];
    auto& query = steps[at];
    if (query.mode != Mode::invoke ||
        (query.helper != "hp_local_byte_positions" && query.helper != "hp_local_byte_query") ||
        query.args[4].kind != K::immediate || ByteQuery::read(query.args[4].bits).use != ByteUse::positions)
        return false;
    if (query.helper == "hp_local_byte_positions") {
        auto type = query.args[5];
        if (type.kind != K::value || definitions[type.id()] >= at)
            return false;
        const auto& form = steps[definitions[type.id()]];
        if (form.mode != Mode::constant || form.literal != rt::transient::form_word(rt::Kind::u32))
            return false;
    }
    // Never move a check across another possible failure or request.
    for (auto j = at + 1; j < i; ++j)
        if (steps[j].mode != Mode::constant && steps[j].mode != Mode::skip && steps[j].mode != Mode::alias)
            return false;
    const auto payload = user.args[0];
    const bool length = user.helper == "hp_local_length";
    user = std::move(query);
    query = Step{};
    query.mode = Mode::skip;
    user.args[5] = {};
    if (length) {
        auto test = ByteQuery::read(user.args[4].bits);
        test.use = ByteUse::count;
        user.helper = "hp_local_byte_query";
        user.args[4] = Arg::imm(test.encode());
    } else {
        user.helper = "hp_local_byte_select";
        user.args[4] = payload;
    }
    return true;
}

// The complete output alphabet is ASCII, or the input was a text
// scalar and the map leaves the encoding of every multibyte scalar
// unchanged. All other maps still validate the bytes they produce.
bool valid_text(const ByteMap& map, bool from_text) {
    for (unsigned i = 0; i < 128; ++i)
        if (uint8_t(map.table[i]) >= 128)
            return false;
    bool ascii = true, preserved = from_text;
    for (unsigned i = 128; i < 256; ++i) {
        const auto mapped = uint8_t(map.table[i]);
        ascii &= mapped < 128;
        preserved &= mapped == i;
    }
    return ascii || preserved;
}

// Match only the direct consumer. Neither a shared intermediate nor
// a request, branch or intervening computation may be crossed.
void mapped_text(const Function& fn, Steps& steps, const ByteClasses& classes,
                 std::span<const size_t> definitions, std::span<const unsigned> uses, size_t i) {
    using namespace rt::transient;
    auto& decode = steps[i];
    const auto& form = decode.args[0];
    const auto& source = decode.args[1];
    if (!i || form.kind != K::value || source.kind != K::value || definitions[form.id()] >= i ||
        definitions[source.id()] >= i || uses[source.id()] != 1)
        return;
    const auto& type = steps[definitions[form.id()]];
    if (type.mode != Mode::constant || type.literal != form_word(rt::Kind::text))
        return;
    // A literal form can be loaded after its argument. hp_retire is
    // only a name for the same word in this calling convention.
    const auto at = definitions[source.id()];
    for (auto k = at + 1; k < i; ++k)
        if (steps[k].mode != Mode::constant &&
            !(steps[k].mode == Mode::alias && fn.code[k].target == "hp_retire"))
            return;
    auto& call = steps[at];
    if (call.mode == Mode::invoke && call.helper == "hp_local_byte_select") {
        decode = std::move(call);
        decode.helper = "hp_local_byte_select_text";
        call = Step{};
        call.mode = Mode::skip;
        return;
    }
    if (call.mode != Mode::invoke || call.entry != Step::Entry::dispatch ||
        call.helper != "hp_local_dynamic" || call.args[1].kind != K::null || call.args[2].kind != K::value)
        return;
    const auto found = fn.direct_calls.find(source.id());
    if (found == fn.direct_calls.end())
        return;
    const auto* map = classes.mapping(found->second, ByteMode::value);
    if (!map)
        return;
    auto data = call.args[2];
    bool from_text = false;
    if (at && definitions[data.id()] == at - 1 && uses[data.id()] == 1) {
        auto& view = steps[at - 1];
        if (view.helper == "hp_local_pack_bytes") {
            data = view.args[1];
            from_text = true;
            view = Step{};
            view.mode = Mode::skip;
        }
    }
    const ByteText shape{from_text, valid_text(*map, from_text)};
    call.helper = "hp_local_mapped_text";
    call.args = {call.args[0], data, Arg::addr(map->symbol), {}, Arg::imm(shape.encode())};
    decode.helper.clear();
    decode.mode = Mode::alias;
    decode.args = {source};
}
} // namespace

// Read the actual table binding after kernel deduplication. Never use a
// source name to identify an equation or infer the meaning of a map.
ByteClasses::ByteClasses(const ir::Program& program) {
    std::map<std::string_view, const ir::ByteMap*, std::less<>> maps;
    for (const auto& map : program.byte_maps)
        if ((map.mode == ByteMode::predicate || map.mode == ByteMode::value) && map.valid())
            maps.emplace(map.symbol, &map);
    if (maps.empty())
        return;
    for (const auto& fn : program.functions) {
        for (size_t i = 1; i < fn.code.size(); ++i) {
            const auto& attach = fn.code[i];
            const auto& rule = fn.code[i - 1];
            if (attach.target != "hp_byte_kernel" || rule.target != "hp_rule_c" ||
                attach.args[0].kind != K::value || attach.args[0].id() != rule.result ||
                rule.args[0].kind != K::address || attach.args[1].kind != K::address)
                continue;
            if (auto it = maps.find(attach.args[1].text); it != maps.end())
                mappings.emplace(rule.args[0].text, it->second);
        }
    }
}

const ir::ByteMap* ByteClasses::mapping(std::string_view body, ByteMode mode) const {
    auto it = mappings.find(body);
    return it != mappings.end() && it->second->mode == mode ? it->second : nullptr;
}

const ByteFilter* ByteClasses::remember(ByteFilter filter) {
    return &symbols.try_emplace(std::move(filter)).first->first;
}

const std::string& ByteClasses::intern(const ByteFilter& filter, bool dense) {
    auto& names = symbols[filter];
    auto& symbol = dense ? names.dense : names.masks;
    if (symbol.empty())
        symbol = "$byte_class_" + std::to_string(++serial);
    return symbol;
}

// Bind after the final consumers have been selected. A compiled class
// can have a dummy threshold. Preserve its complete truth set in the
// reduction key, even when two queries have identical descriptors.
ByteClasses::Spans ByteClasses::bind_spans(std::span<Step> steps, Target target) {
    Spans result;
    if (target.scalar)
        return result;
    using R = ByteReduction::Mode;
    for (auto& step : steps) {
        const bool typed = step.helper == "hp_local_byte_positions";
        if (step.mode != Mode::invoke || (!typed && step.helper != "hp_local_byte_query") ||
            step.args[4].kind != K::immediate || typed == (step.args[5].kind == K::null))
            continue;
        const auto query = ByteQuery::read(step.args[4].bits);
        if (!query.valid() || (typed && query.use != ByteUse::positions))
            continue;
        R mode;
        switch (query.use) {
        case ByteUse::positions:
        case ByteUse::count:
        case ByteUse::odd:
            // The object contract permits POPCNT only on an AVX target.
            if (!(target.avx && target.avx2 && target.popcnt))
                continue;
            mode = query.use == ByteUse::positions ? R::positions : R::count;
            break;
        case ByteUse::any:
        case ByteUse::first_true:
            mode = R::first_true;
            break;
        case ByteUse::all:
        case ByteUse::first_false:
            mode = R::first_false;
            break;
        default:
            continue;
        }
        Source source = query.test;
        if (step.byte_filter) {
            if (!(target.avx && target.avx2) && std::holds_alternative<ByteBitmap>(step.byte_filter->pattern))
                continue;
            source = *step.byte_filter;
        }
        auto& symbol = reductions[{source, mode}];
        if (symbol.empty())
            symbol = "$byte_span_" + std::to_string(reductions.size());
        if (mode == R::positions) {
            step.helper = "hp_local_byte_enumerate";
            step.args[4] = Arg::addr(symbol);
            if (!typed)
                step.args[5] = Arg::imm(0);
            ++result.positions;
        } else {
            step.helper = "hp_local_byte_reduce";
            step.args[5] = Arg::addr(symbol);
            ++result.reductions;
        }
    }
    return result;
}

unsigned byte_filters(const Function& fn, Steps& steps, ByteClasses& classes,
                      std::span<const size_t> definitions, std::span<const size_t> regions,
                      std::span<const unsigned> uses) {
    unsigned count = 0;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& step = steps[i];
        if (step.helper == "hp_local_byte_query" || step.helper == "hp_local_byte_positions" ||
            step.helper == "hp_local_byte_select" || step.helper == "hp_local_byte_select_text") {
            Filter filter{classes, fn, steps, definitions, regions, uses, i, {}};
            if (filter.rebind())
                ++count;
            continue;
        }
        if (step.helper == "hp_local_decode") {
            mapped_text(fn, steps, classes, definitions, uses, i);
            continue;
        }
        if (step.helper == "hp_local_guard") {
            Filter filter{classes, fn, steps, definitions, regions, uses, i, {}};
            filter.decision();
            continue;
        }
        const bool select = step.helper == "hp_local_select" && unlabelled(step);
        if ((select || step.helper == "hp_local_length") && position_user(steps, definitions, uses, i))
            continue;
        const bool typed = step.helper == "hp_local_typed_where";
        ByteUse use;
        if (typed || step.helper == "hp_local_where" || select)
            use = ByteUse::positions;
        else if (step.helper == "hp_local_where_count")
            use = ByteUse::count;
        else if ((step.helper == "hp_local_fold_and" || step.helper == "hp_local_fold_or" ||
                  step.helper == "hp_local_fold_xor") &&
                 step.args[0].kind == K::null && unlabelled(step))
            use = step.helper == "hp_local_fold_and"  ? ByteUse::all
                  : step.helper == "hp_local_fold_or" ? ByteUse::any
                                                      : ByteUse::odd;
        else
            continue;
        Filter filter{classes, fn, steps, definitions, regions, uses, i, {}};
        if (filter.lower(use, typed))
            ++count;
    }
    // Give guards, positions and folds first choice. Work backwards
    // so the outermost remaining Boolean expression wins.
    for (size_t i = steps.size(); i-- > 0;) {
        const auto& op = steps[i].helper;
        if (op == "hp_local_not" || op == "hp_local_or" || op == "hp_local_and" || op == "hp_local_member" ||
            op == "hp_local_byte_query") {
            Filter filter{classes, fn, steps, definitions, regions, uses, i, {}};
            if (filter.dense())
                ++count;
        }
    }
    return count;
}
} // namespace hap::x64::value_code
