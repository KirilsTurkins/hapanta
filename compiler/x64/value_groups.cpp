#include "x64/value_plan.hpp"
#include "x64/value_literals.hpp"
#include "x64/value_windows.hpp"
#include "common/byte_edge.hpp"
#include "common/byte_window.hpp"
#include "common/byte_reduction.hpp"
#include "common/join_query.hpp"
#include "common/member_query.hpp"
#include "common/form_info.hpp"
#include "common/value_field.hpp"
#include "common/kind_name.hpp"

#include <algorithm>
#include <numeric>

namespace hap::x64::value_code {
namespace {
using namespace ir;
using K = Arg::Kind;
using Mode = Step::Mode;

// Unknown text contributes no bit to a membership test.
uint64_t kind_bit(std::string_view key) {
    static_assert(std::size(rt::kind_names) <= 64);
    const auto found = std::ranges::find(rt::kind_names, key);
    return found == std::end(rt::kind_names) ? 0 : uint64_t{1} << (found - std::begin(rt::kind_names));
}

// A group may consume only private intermediate values in the same
// straight-line region. Treat callbacks, requests and recovery inputs
// as boundaries. The order of all other instructions stays unchanged.
struct Groups {
    const Function& fn;
    Steps& steps;
    std::vector<size_t> definitions, region, checkpoints;
    std::vector<unsigned> uses;

    Groups(const Function& body, Steps& plan)
        : fn(body), steps(plan), definitions(fn.values + 1, steps.size()), region(steps.size()),
          uses(fn.values + 1) {
        std::vector<Id> root(uses.size());
        std::iota(root.begin(), root.end(), Id{0});
        size_t block = 0;
        for (size_t i = 0; i < steps.size(); ++i) {
            const auto& op = fn.code[i];
            auto& step = steps[i];
            const bool checkpoint =
                step.continuation || (op.action == Action::call &&
                                      (op.target == "hp_call_now" || op.target == "hp_io_now" ||
                                       op.target == "hp_call" || step.helper == "hp_local_native" ||
                                       step.helper == "hp_local_byte_pair" || step.mode == Mode::decline));
            if (checkpoint)
                checkpoints.push_back(i);
            if (op.action != Action::call || checkpoint)
                ++block;
            region[i] = block;
            if (op.result)
                definitions[op.result] = i;
            if (op.target == "hp_retire" && step.mode == Mode::alias && step.args[0].kind == K::value) {
                // Compact words have no retirement operation. Discard
                // the dead operand, retaining the SSA name for recovery.
                root[op.result] = root.at(step.args[0].id());
                step.args = {Arg::value(root[op.result])};
                continue;
            }
            for (auto& arg : step.args)
                if (arg.kind == K::value) {
                    arg = Arg::value(root.at(arg.id()));
                    ++uses.at(arg.id());
                }
            for (auto id : step.inputs())
                ++uses.at(root.at(static_cast<uint8_t>(id)));
        }
    }

    bool single(Id id, size_t at) const {
        return uses.at(id) == 1 && definitions[id] < at && region[definitions[id]] == region[at];
    }
    void pack(size_t at, const char* helper, std::string slots, const std::string& names,
              const std::vector<size_t>& remove) {
        for (auto i : remove) {
            steps[i] = Step{};
            steps[i].mode = Mode::skip;
        }
        auto& step = steps[at];
        step.mode = Mode::gather;
        step.helper = helper;
        step.args = {Arg{}, Arg::str(slots + names), Arg::imm(slots.size())};
    }
    void count(size_t at) {
        auto& step = steps[at];
        const auto id = step.args[1].id();
        if (!single(id, at))
            return;
        auto& input = steps[definitions[id]];
        if (input.helper == "hp_local_field_names") {
            step.helper = "hp_local_field_count";
        } else if (input.helper == "hp_local_shape") {
            step.helper = "hp_local_shape_rank";
        } else if (input.helper == "hp_local_axes") {
            step.helper = "hp_local_axis_count";
        } else if (input.helper == "hp_local_pack_bytes") {
            for (auto k = definitions[id] + 1; k < at; ++k)
                if (steps[k].mode != Mode::alias && steps[k].mode != Mode::skip)
                    return;
            borrow(definitions[id]);
            step.helper = "hp_local_utf8_length";
        } else {
            return;
        }
        step.args[1] = input.args[1];
        input = Step{};
        input.mode = Mode::skip;
    }
    // Keep the selector itself live. A take or drop of where still
    // denotes a positional gather. Other brackets can denote masks,
    // scalar items, ranges or named axes and keep their own operation.
    bool positions(const Arg& arg, size_t at) const {
        if (arg.kind != K::value || definitions.at(arg.id()) >= at)
            return false;
        const auto& input = steps[definitions[arg.id()]];
        if (input.helper == "hp_local_take" || input.helper == "hp_local_drop") {
            const auto& source = input.args[1];
            return source.kind == K::value && definitions.at(source.id()) < definitions[arg.id()] &&
                   steps[definitions[source.id()]].helper == "hp_local_where";
        }
        return input.helper == "hp_local_where";
    }
    void selected_each(size_t at) {
        auto& step = steps[at];
        const auto& data = step.args[1];
        if (step.mode != Mode::invoke || step.args[0].kind != K::null || data.kind != K::value ||
            !single(data.id(), at))
            return;
        const auto index = definitions[data.id()];
        auto& input = steps[index];
        const auto& label = input.args[2];
        if (input.mode != Mode::invoke || input.helper != "hp_local_select" ||
            (label.kind != K::null && (label.kind != K::string || !label.text.empty())) ||
            !positions(input.args[1], index))
            return;
        for (auto k = index + 1; k < at; ++k)
            if (steps[k].mode != Mode::alias && steps[k].mode != Mode::skip)
                return;
        step.helper = "hp_local_selected_each";
        step.args[0] = input.args[0];
        step.args[1] = input.args[1];
        input = Step{};
        input.mode = Mode::skip;
    }
    // The result of shape or axes is a positional vector. Preserve
    // named selectors and shared intermediate vectors. Keep the key
    // dynamic so negative ordinals and other selection modes survive.
    void dimension(size_t at) {
        auto& step = steps[at];
        const auto& label = step.args[2];
        if (label.kind != K::null && (label.kind != K::string || !label.text.empty()))
            return;
        const auto& data = step.args[0];
        if (data.kind != K::value || !single(data.id(), at))
            return;
        auto& input = steps[definitions[data.id()]];
        if (input.helper == "hp_local_shape")
            step.helper = "hp_local_shape_item";
        else if (input.helper == "hp_local_axes")
            step.helper = "hp_local_axis_item";
        else
            return;
        step.args = {step.args[1], input.args[1]};
        input = Step{};
        input.mode = Mode::skip;
    }
    // The UTF-8 primitive already requires a scalar text value.
    // A check serving any other use must stay where it was.
    size_t text_check(const Step& bytes, size_t at) const {
        const auto& input = bytes.args[1];
        if (bytes.helper != "hp_local_pack_bytes" || input.kind != K::value || !single(input.id(), at))
            return steps.size();
        const auto check = definitions[input.id()];
        const auto& type = steps[check].args[1];
        if (steps[check].helper != "hp_local_check" || type.kind != K::value ||
            definitions[type.id()] >= check)
            return steps.size();
        const auto& form = steps[definitions[type.id()]];
        return form.mode == Mode::constant && form.literal == rt::transient::form_word(rt::Kind::text)
                   ? check
                   : steps.size();
    }
    void borrow(size_t at) {
        auto check = text_check(steps[at], at);
        if (check + 1 != at)
            return;
        steps[at].args[1] = steps[check].args[0];
        steps[check] = Step{};
        steps[check].mode = Mode::skip;
    }
    // Each entry in a typed position list is a zero-based offset into
    // the checked byte span. A small positive shift cannot overflow, so
    // evaluating another producer before the cut cannot reorder a fault.
    bool bounded_offset(const Arg& source, size_t i, int64_t delta) const {
        const auto origin = definitions[source.id()];
        if (origin >= i || delta < 0 || delta > UINT32_MAX - (ByteReduction::input_limit - 1))
            return false;
        // A guard may observe an earlier position list. The successful
        // definition still bounds its immutable contents on either arm.
        // Never carry this proof through a request or a resumed call.
        // The add itself and the cut must still be in the same region.
        if (region[origin] != region[i]) {
            auto stop = std::ranges::lower_bound(checkpoints, origin);
            if (stop != checkpoints.end() && *stop <= i)
                return false;
        }
        const auto& query = steps[origin];
        return query.mode == Mode::invoke && !query.continuation &&
               query.helper == "hp_local_byte_positions" && query.args[4].kind == K::immediate &&
               ByteQuery::read(query.args[4].bits).use == ByteUse::positions &&
               query.args[5].kind == K::value;
    }
    bool part_offset(size_t at, size_t side, size_t i, bool separated) {
        using namespace rt::transient;
        auto& input = steps[at].args[side];
        auto& offset = steps[at].args[4 + side];
        if (offset.kind == K::immediate || input.kind != K::value || definitions[input.id()] != i ||
            !single(input.id(), at))
            return false;
        const auto& op = steps[i];
        const bool sub = op.helper == "hp_local_sub";
        if (op.mode != Mode::invoke || op.continuation || (!sub && op.helper != "hp_local_add"))
            return false;
        for (unsigned index = 0; index <= unsigned(!sub); ++index) {
            const auto& source = op.args[index];
            const auto& amount = op.args[1 - index];
            if (source.kind != K::value || amount.kind != K::value || definitions[amount.id()] >= i)
                continue;
            const auto& value = steps[definitions[amount.id()]];
            if (value.mode != Mode::constant || (value.literal & (mask | wide_bit)) != index_tag)
                continue;
            const auto delta = sub ? -number_value(value.literal) : number_value(value.literal);
            if (separated && !bounded_offset(source, i, delta))
                continue;
            input = source;
            offset = Arg::imm(static_cast<uint64_t>(delta));
            return true;
        }
        return false;
    }
    // A private start/stop pair can feed a cut directly. Only adjacent
    // arithmetic may move into the cut without a range proof.
    bool parts(size_t at) {
        auto& step = steps[at];
        const auto row = step.args[0];
        if (row.kind != K::value || !single(row.id(), at))
            return false;
        const auto constructor = definitions[row.id()];
        const auto& pair = steps[constructor];
        if (pair.helper != "hp_local_fields_2" || pair.args[2].text != "\005start\004stop")
            return false;
        step.helper = step.helper == "hp_local_cut" ? "hp_local_parts" : "hp_local_text_parts";
        step.args = {pair.args[0], pair.args[1], step.args[1]};
        steps[constructor] = Step{};
        steps[constructor].mode = Mode::skip;
        for (size_t i = at; i-- > 0;) {
            auto& op = steps[i];
            if (op.mode == Mode::constant || op.mode == Mode::alias || op.mode == Mode::capture ||
                op.mode == Mode::skip)
                continue;
            if (!part_offset(at, 0, i, false) && !part_offset(at, 1, i, false))
                break;
            op = Step{};
            op.mode = Mode::skip;
        }
        return true;
    }
    // Run after byte filters have determined which searches produce
    // bounded u32 positions. Supply both displacements to the helper.
    void finish_parts(size_t at) {
        auto& args = steps[at].args;
        for (size_t side = 0; side < 2; ++side) {
            auto& offset = args[4 + side];
            if (offset.kind == K::immediate)
                continue;
            const auto& input = args[side];
            if (input.kind == K::value) {
                const auto i = definitions[input.id()];
                if (part_offset(at, side, i, true)) {
                    steps[i] = Step{};
                    steps[i].mode = Mode::skip;
                    continue;
                }
            }
            offset = Arg::imm(0);
        }
    }
    // Compare the validated UTF-8 slices directly. The use count
    // includes recovery inputs, even when the ordinary value is dead.
    void match_parts(size_t at) {
        auto& step = steps[at];
        const bool different = step.helper == "hp_local_different";
        if (step.mode != Mode::invoke || step.continuation || (!different && step.helper != "hp_local_same"))
            return;
        for (unsigned side = 0; side < 2; ++side) {
            const auto& input = step.args[side];
            const auto& expected = step.args[1 - side];
            if (input.kind != K::value || expected.kind != K::value || !single(input.id(), at))
                continue;
            const auto i = definitions[input.id()];
            auto& parts = steps[i];
            if (parts.mode != Mode::invoke || parts.continuation || parts.helper != "hp_local_text_parts" ||
                parts.args[4].kind != K::immediate || parts.args[5].kind != K::immediate)
                continue;
            const PartMatch plan{static_cast<int64_t>(parts.args[4].bits),
                                 static_cast<int64_t>(parts.args[5].bits), different};
            if (!plan.valid())
                continue;
            for (size_t j = i + 1; j < at; ++j) {
                const auto mode = steps[j].mode;
                if (mode != Mode::constant && mode != Mode::alias && mode != Mode::skip &&
                    mode != Mode::capture)
                    return;
            }
            step.helper = "hp_local_match_parts";
            step.args = {parts.args[0], parts.args[1], parts.args[2],
                         Arg{},         expected,      Arg::imm(plan.encode())};
            parts = Step{};
            parts.mode = Mode::skip;
            return;
        }
    }
    // Two UTF-8 views feeding the same split can borrow the original
    // text arguments directly. Keep each check unless the complete
    // region is just those checks, views and infallible operands.
    void split(size_t at) {
        auto& step = steps[at];
        std::array<Arg, 2> actual;
        std::array<size_t, 2> views, checks;
        for (unsigned i = 0; i < 2; ++i) {
            auto& arg = step.args[i];
            if (arg.kind != K::value || !single(arg.id(), at))
                return;
            auto& bytes = steps[views[i] = definitions[arg.id()]];
            checks[i] = text_check(bytes, views[i]);
            if (checks[i] == steps.size())
                return;
            actual[i] = steps[checks[i]].args[0];
        }
        for (auto i = std::min(checks[0], checks[1]); i < at; ++i) {
            auto mode = steps[i].mode;
            if (i != views[0] && i != views[1] && i != checks[0] && i != checks[1] &&
                mode != Mode::constant && mode != Mode::alias && mode != Mode::capture && mode != Mode::skip)
                return;
        }
        for (auto i : {views[0], views[1], checks[0], checks[1]}) {
            steps[i] = Step{};
            steps[i].mode = Mode::skip;
        }
        step.helper = "hp_local_split_text";
        step.args = {actual[0], actual[1]};
    }
    // A scalar form test needs neither the complete shape nor the
    // element description of a record array. Keep other uses of the
    // description intact, including any required by a continuation.
    void classification(size_t at) {
        auto& step = steps[at];
        for (auto side : {0, 1}) {
            const auto& type = step.args[side];
            const auto& expected = step.args[1 - side];
            if (type.kind != K::value || expected.kind != K::value || !single(type.id(), at) ||
                definitions[expected.id()] >= at)
                continue;
            auto& query = steps[definitions[type.id()]];
            const auto& form = steps[definitions[expected.id()]];
            auto negate = Arg::imm(step.helper == "hp_local_different");
            if (query.helper == "hp_local_type" && form.mode == Mode::constant &&
                rt::transient::primitive_form(form.literal)) {
                step.args = {query.args[1], Arg::imm(form.literal), negate};
                step.helper = "hp_local_is_type";
            } else if (query.helper == "hp_local_form_part" && query.args[2].kind == K::immediate &&
                       query.args[2].bits == static_cast<uint64_t>(FormPart::kind) &&
                       form.helper == "hp_local_literal" && !form.args[2].bits) {
                // Reflection is exact. A byte vector, an unknown spelling
                // or a value observed elsewhere keeps its original path.
                auto bit = kind_bit(form.args[0].text);
                if (!bit)
                    continue;
                step.args = {query.args[1], Arg::imm(bit), negate};
                step.helper = "hp_local_is_kind";
            } else
                continue;
            query = Step{};
            query.mode = Mode::skip;
            return;
        }
    }
    // Pre-encode a private list of text alternatives once. A kind
    // query can instead test the mask of all known spellings.
    void choices(size_t at) {
        auto& step = steps[at];
        const auto key = step.args[0], set = step.args[1];
        if (set.kind != K::value || !single(set.id(), at))
            return;
        auto& literal = steps[definitions[set.id()]];
        if (literal.mode != Mode::vector_literal ||
            literal.literal != static_cast<Word>(rt::transient::Layout::strings) ||
            literal.args[0].text.size() > 4096 + literal_header)
            return;
        const auto count = literal.args[1].bits;
        const auto words = text_entries(literal).value();
        std::string packed;
        uint64_t kinds = 0;
        for (size_t i = 0; i < count; ++i) {
            const auto item = words[i];
            kinds |= kind_bit(item);
            auto code = rt::transient::field_code(item);
            packed.append(reinterpret_cast<const char*>(&code), sizeof(code));
            if (code & rt::transient::full_name)
                packed.append(item);
        }
        literal = Step{};
        literal.mode = Mode::skip;
        if (key.kind == K::value && single(key.id(), at)) {
            auto& query = steps[definitions[key.id()]];
            if (query.helper == "hp_local_form_part" && query.args[2].kind == K::immediate &&
                query.args[2].bits == static_cast<uint64_t>(FormPart::kind)) {
                step.args = {query.args[1], Arg::imm(kinds), Arg::imm(0)};
                step.helper = "hp_local_is_kind";
                query = Step{};
                query.mode = Mode::skip;
                return;
            }
        }
        step.args = {key, Arg::str(std::move(packed)), Arg::imm(count)};
        step.helper = "hp_local_choices";
    }
    // Run after the byte classifier. A static byte alphabet can already
    // use its native mask kernel. This handles dynamic sets and text.
    void membership(size_t at) {
        auto& step = steps[at];
        if (step.mode != Mode::invoke || step.args[1].kind != K::value || !single(step.args[1].id(), at))
            return;
        const auto start = definitions[step.args[1].id()];
        auto& input = steps[start];
        if (input.mode != Mode::invoke)
            return;
        MemberQuery query{MemberUse::count};
        if (step.helper == "hp_local_length" && input.helper == "hp_local_member_query") {
            query = MemberQuery::read(input.args[2].bits);
            if (query.use != MemberUse::positions && query.use != MemberUse::indices)
                return;
            query.use = MemberUse::count;
        } else {
            if (input.helper == "hp_local_choices" && input.args[2].kind == K::immediate &&
                input.args[2].bits && input.args[2].bits <= UINT32_MAX)
                query.vocabulary = static_cast<uint32_t>(input.args[2].bits);
            else if (input.helper != "hp_local_member")
                return;
            if (step.helper == "hp_local_typed_where") {
                const auto& type = step.args[0];
                if (type.kind != K::value || definitions[type.id()] >= at)
                    return;
                const auto& form = steps[definitions[type.id()]];
                if (form.mode != Mode::constant || form.literal != rt::transient::form_word(rt::Kind::u32))
                    return;
                query.use = MemberUse::indices;
            } else if (step.helper == "hp_local_where")
                query.use = MemberUse::positions;
            else if (step.helper != "hp_local_where_count") {
                const auto& axis = step.args[2];
                if (step.args[0].kind != K::null ||
                    (axis.kind != K::null && (axis.kind != K::string || !axis.text.empty())))
                    return;
                if (step.helper == "hp_local_fold_and")
                    query.use = MemberUse::all;
                else if (step.helper == "hp_local_fold_or")
                    query.use = MemberUse::any;
                else if (step.helper == "hp_local_fold_xor")
                    query.use = MemberUse::odd;
                else
                    return;
            }
        }
        // Keep all possible faults and effects in their original order.
        for (auto k = start + 1; k < at; ++k)
            if (steps[k].mode != Mode::skip && steps[k].mode != Mode::constant &&
                steps[k].mode != Mode::alias)
                return;
        step.helper = "hp_local_member_query";
        step.args = {input.args[0], input.args[1], Arg::imm(query.encode())};
        input = Step{};
        input.mode = Mode::skip;
    }
    void search(size_t at) {
        auto& step = steps[at];
        const bool mask = step.helper == "hp_local_where";
        const auto& input = step.args[mask ? 1 : 0];
        if (input.kind != K::value || !single(input.id(), at))
            return;
        auto& prior = steps[definitions[input.id()]];
        if (mask && (prior.helper == "hp_local_equal" || prior.helper == "hp_local_ne")) {
            step.args = {prior.args[0], prior.args[1], Arg::imm(prior.helper == "hp_local_ne")};
            step.helper = "hp_local_matching_positions";
        } else if (!mask && prior.helper == "hp_local_reverse") {
            step.args[0] = prior.args[1];
            step.helper =
                step.helper == "hp_local_lookup" ? "hp_local_reverse_lookup" : "hp_local_reverse_position";
        } else
            return;
        prior = Step{};
        prior.mode = Mode::skip;
    }
    // A validated mask can be observed independently from the front
    // and back, even on different branches. Count every use, including
    // any captured by a recovery suffix or an argument descriptor.
    void edges() {
        struct Edge {
            size_t at;
            ByteEdge edge;
        };
        std::map<Id, std::vector<Edge>> candidates;
        for (size_t i = 0; i < steps.size(); ++i) {
            const auto& step = steps[i];
            const auto& name = step.helper;
            const auto reverse = name == "hp_local_reverse_lookup" || name == "hp_local_reverse_position";
            if (!reverse && name != "hp_local_lookup" && name != "hp_local_positions")
                continue;
            const auto& mask = step.args[0];
            const auto& key = step.args[1];
            if (mask.kind != K::value || key.kind != K::value || definitions[mask.id()] >= i ||
                definitions[key.id()] >= i)
                continue;
            const auto& query = steps[definitions[mask.id()]];
            const auto& flag = steps[definitions[key.id()]];
            if (query.helper != "hp_local_byte_query" || query.args[4].kind != K::immediate ||
                flag.mode != Mode::constant ||
                (flag.literal != rt::transient::no && flag.literal != rt::transient::yes))
                continue;
            auto shape = ByteQuery::read(query.args[4].bits);
            if (!shape.valid() || shape.use != ByteUse::flags)
                continue;
            auto unwrapped = name == "hp_local_positions" || name == "hp_local_reverse_position";
            candidates[mask.id()].push_back(
                {i, ByteEdge::make(shape, flag.literal == rt::transient::yes, reverse, unwrapped)});
        }
        for (const auto& [id, readers] : candidates) {
            if (readers.size() != uses[id])
                continue;
            auto& query = steps[definitions[id]];
            const auto threshold = query.args[0];
            const auto data = query.args[1];
            // Retain the operand checks at the definition. Even a branch
            // that skips both searches must observe an invalid operand.
            query.helper = "hp_local_byte_stream";
            query.args = {data, threshold};
            for (auto reader : readers) {
                auto& step = steps[reader.at];
                step.helper = "hp_local_byte_edge";
                step.args = {Arg::value(id), threshold, Arg::imm(reader.edge.encode())};
            }
        }
    }
    void probe(size_t at) {
        auto& step = steps[at];
        auto index = definitions.at(step.args[0].id());
        if (index >= at)
            return;
        const auto& literal = steps[index];
        const auto& key = literal.args[0].text;
        if (literal.helper != "hp_local_literal" || literal.args[2].bits || key.empty() ||
            key.find('.') != key.npos)
            return;
        // A nonempty literal with no separator is already a valid path.
        // Look up that one field without decoding the selector each time.
        step.helper = step.helper == "hp_local_probe_exists" ? "hp_local_has" : "hp_local_optional";
        step.args = {step.args[1], Arg::imm(key.size()), Arg::str(key)};
    }
    void overlay(size_t at) {
        auto& step = steps[at];
        if (step.args[1].kind != K::value || !single(step.args[1].id(), at))
            return;
        auto& record = steps[definitions[step.args[1].id()]];
        if (record.helper != "hp_local_record" || record.args[0].kind != K::value ||
            !single(record.args[0].id(), at))
            return;
        auto& item = steps[definitions[record.args[0].id()]];
        if (item.helper != "hp_local_named_field" || item.args[0].kind != K::null)
            return;
        // A private, one-member overlay can read the original record
        // and the new pair directly. Neither input record is mutated.
        step.helper = "hp_local_overlay";
        step.args = {step.args[0], item.args[1], item.args[2]};
        record = item = Step{};
        record.mode = item.mode = Mode::skip;
    }
    // A closure owns a fixed ordinal environment. Gather its words directly
    // only when the complete chain and both parameter patterns are known.
    void closure(size_t at) {
        const auto plain = [&](const Arg& pattern) {
            if (pattern.kind == K::immediate)
                return pattern.bits == rt::transient::wildcard;
            if (pattern.kind != K::value || definitions[pattern.id()] >= at)
                return false;
            const auto& step = steps[definitions[pattern.id()]];
            return step.mode == Mode::constant && step.literal == rt::transient::wildcard;
        };
        const auto body = steps[at].args[0];
        const bool dyad = steps[at].helper == "hp_local_rule_pp";
        if (body.kind != K::address || !plain(steps[at].args[2]) || (dyad && !plain(steps[at].args[4])))
            return;
        std::string slots;
        std::vector<size_t> remove;
        auto prefix = steps[at].args[1];
        size_t width = 0;
        while (prefix.kind == K::value) {
            const auto id = prefix.id();
            if (!single(id, at))
                return;
            const auto i = definitions[id];
            const auto& slot = steps[i];
            if (slot.helper != "hp_local_slot" || slot.args[1].kind != K::value ||
                slot.args[1].id() > UINT8_MAX || slot.args[4].kind != K::immediate)
                return;
            const auto layout = slot.args[4].bits;
            if (!width)
                width = layout >> 32;
            if (width > 32 || slots.size() >= width || layout >> 32 != width ||
                uint32_t(layout) != width - slots.size())
                return;
            slots.push_back(static_cast<char>(slot.args[1].id()));
            remove.push_back(i);
            prefix = slot.args[0];
        }
        if (prefix.kind != K::null || slots.empty() || slots.size() != width)
            return;
        std::reverse(slots.begin(), slots.end());
        pack(at, "hp_local_closure", std::move(slots), {}, remove);
        steps[at].args[4] = body;
        steps[at].args[5] = Arg::imm(dyad);
    }
    // A wide record can defer its private, statically named prefixes
    // across a direct pure equation. Its operands stay in saved slots.
    // The calls, live binding checks and fallback sites stay in place.
    // Scan disjoint gaps between builders, never across a request.
    bool record_gap(size_t field, size_t next) const {
        if (field >= next)
            return false;
        if (region[field] == region[next])
            return true;
        for (auto k = field + 1; k <= next; ++k) {
            if (region[k] == region[k - 1])
                continue;
            const auto& call = steps[k];
            if (fn.code[k].action != Action::call || fn.code[k].target != "hp_call" ||
                call.mode != Mode::invoke || call.entry == Step::Entry::dispatch || call.continuation ||
                call.helper == "hp_local_native" || call.helper == "hp_local_byte_pair")
                return false;
        }
        return true;
    }
    void fields(size_t at) {
        std::map<std::string, Id, std::less<>> ordered;
        std::vector<size_t> remove;
        auto prefix = steps[at].args[0];
        auto next = at;
        while (prefix.kind == K::value) {
            auto id = prefix.id();
            if (uses.at(id) != 1 || remove.size() >= 32)
                return;
            auto i = definitions[id];
            if (!record_gap(i, next))
                return;
            next = i;
            const auto& step = steps[i];
            const auto& name = step.args[2].text;
            if (step.helper != "hp_local_with" || step.args[1].kind != K::value ||
                step.args[1].id() > UINT8_MAX || step.args[2].kind != K::string || name.empty() ||
                name.size() > UINT8_MAX || name.find('\0') != name.npos ||
                !ordered.emplace(name, step.args[1].id()).second)
                return;
            remove.push_back(i);
            prefix = step.args[0];
        }
        if (prefix.kind != K::null || remove.size() < 5)
            return;
        std::string slots, names;
        for (const auto& [key, id] : ordered) {
            slots.push_back(static_cast<char>(id));
            names.push_back(static_cast<char>(key.size()));
            names += key;
        }
        pack(at, "hp_local_fields", std::move(slots), names, remove);
    }
    // Each private join contributes only its leaves. The same walk
    // serves both the allocating result and the observation paths.
    struct Leaves {
        std::string slots;
        std::vector<size_t> remove;
        bool known = false, encodes = false;
    };
    bool pieces(const Arg& value, size_t at, Leaves& out) const {
        if (value.kind != K::value || out.slots.size() >= rt::transient::join_slots)
            return false;
        auto id = value.id();
        const auto i = definitions[id];
        if (i < at) {
            const auto& input = steps[i];
            if (input.helper == "hp_local_join" && single(id, at)) {
                out.remove.push_back(i);
                return pieces(input.args[0], at, out) && pieces(input.args[1], at, out);
            }
            out.encodes |= input.helper == "hp_local_pack_bytes";
            out.known |= input.helper == "hp_local_literal" || input.helper == "hp_local_pack_bytes" ||
                         input.helper == "hp_local_decode";
        }
        out.slots.push_back(static_cast<char>(id));
        return true;
    }
    // Converting concatenated text to UTF-8 distributes over the
    // concatenation. Preserve the conversion boundary as a constraint
    // on each leaf, even if a run of empty strings has zero total size.
    bool encoded_spans(size_t at, const Leaves& joined) {
        using rt::transient::SpanSource;
        Leaves expanded;
        std::string sources;
        bool converted = false;
        for (auto slot : joined.slots) {
            const auto id = static_cast<uint8_t>(slot);
            const auto i = definitions[id];
            if (!single(id, at) || steps[i].helper != "hp_local_pack_bytes" ||
                steps[i].mode != Mode::invoke || steps[i].continuation) {
                if (expanded.slots.size() == rt::transient::join_slots)
                    return false;
                expanded.slots.push_back(slot);
                sources.push_back(static_cast<char>(SpanSource::bytes));
                continue;
            }

            const auto check = text_check(steps[i], i);
            const auto& value = check < i ? steps[check].args[0] : steps[i].args[1];
            if (!pieces(value, at, expanded))
                return false;
            if (check < i)
                expanded.remove.push_back(check);
            expanded.remove.push_back(i);
            sources.resize(expanded.slots.size(), static_cast<char>(SpanSource::text));
            converted = true;
        }
        if (!converted)
            return false;
        expanded.remove.insert(expanded.remove.end(), joined.remove.begin(), joined.remove.end());
        // A declined primitive replays the original checks. Never defer
        // a possible failure past an independent call, request or guard.
        const auto first = *std::ranges::min_element(expanded.remove);
        for (auto i = first + 1; i < at; ++i) {
            const auto& mid = steps[i];
            if (mid.continuation)
                return false;
            if (!local_read(mid) && mid.helper != "hp_local_length" && mid.helper != "hp_local_show" &&
                std::ranges::find(expanded.remove, i) == expanded.remove.end())
                return false;
        }
        pack(at, "hp_local_encoded_spans", std::move(expanded.slots), sources, expanded.remove);
        return true;
    }
    void spans(size_t at) {
        Leaves out;
        const auto& args = steps[at].args;
        if (!pieces(args[0], at, out) || !pieces(args[1], at, out) || !out.known)
            return;
        if ((!out.encodes || !encoded_spans(at, out)) && out.slots.size() >= 3)
            pack(at, "hp_local_spans", std::move(out.slots), {}, out.remove);
    }
    static bool local_read(const Step& mid) {
        return !mid.continuation &&
               (mid.mode == Mode::constant || mid.mode == Mode::capture || mid.mode == Mode::alias ||
                mid.mode == Mode::skip || mid.helper == "hp_local_field" ||
                mid.helper == "hp_local_literal" || mid.helper == "hp_local_pack_bytes");
    }
    // A delimiter split produces one or more valid UTF-8 fields. An
    // observer may bypass the list only if no other path or checkpoint
    // needs it. Keep the arguments and any later reads in source order.
    void split_result(size_t at) {
        auto& step = steps[at];
        if (step.mode != Mode::invoke || step.continuation)
            return;
        const char* helper;
        unsigned which;
        Arg extra;
        if (step.helper == "hp_local_text_join") {
            which = 2;
            helper = "hp_local_replace_text";
            extra = step.args[1];
        } else if (step.helper == "hp_local_length") {
            which = 1;
            helper = "hp_local_split_count";
        } else if (step.helper == "hp_local_empty_guard" && step.args[2].kind == K::immediate) {
            which = 1;
            helper = "hp_local_split_empty";
            extra = step.args[2];
        } else if (step.helper == "hp_local_select") {
            const auto& label = step.args[2];
            if (label.kind != K::null && (label.kind != K::string || !label.text.empty()))
                return;
            which = 0;
            helper = "hp_local_split_item";
            extra = step.args[1];
        } else
            return;
        const auto& value = step.args[which];
        if (value.kind != K::value || !single(value.id(), at))
            return;
        const auto from = definitions[value.id()];
        auto& split = steps[from];
        if (split.helper != "hp_local_split_text")
            return;
        for (auto i = from + 1; i < at; ++i)
            if (!local_read(steps[i]))
                return;
        step.helper = helper;
        step.args = {split.args[0], split.args[1], std::move(extra)};
        split = Step{};
        split.mode = Mode::skip;
    }
    void observe(size_t at) {
        using rt::transient::JoinQuery;
        const auto& step = steps[at];
        const auto& op = step.helper;
        JoinQuery query;
        if (op == "hp_local_same")
            query = JoinQuery::same;
        else if (op == "hp_local_different")
            query = JoinQuery::different;
        else if (op == "hp_local_equal")
            query = JoinQuery::equal;
        else if (op == "hp_local_ne")
            query = JoinQuery::unequal;
        else if (op == "hp_local_length")
            query = JoinQuery::count;
        else if (op == "hp_local_utf8_length")
            query = JoinQuery::utf8;
        else if (op == "hp_local_empty_guard")
            query = step.args[2].bits ? JoinQuery::nonempty : JoinQuery::empty;
        else
            return;
        const bool compare = query == JoinQuery::same || query == JoinQuery::different ||
                             query == JoinQuery::equal || query == JoinQuery::unequal;
        Leaves out;
        if (!pieces(step.args[compare ? 0 : 1], at, out))
            return;
        const auto split = out.slots.size();
        if ((compare && !pieces(step.args[1], at, out)) || out.remove.empty())
            return;

        // A later argument can be a constant or a read that declines
        // locally. Do not postpone a join past a call that can fault.
        const auto first = *std::ranges::min_element(out.remove);
        for (auto i = first + 1; i < at; ++i) {
            const auto& mid = steps[i];
            if (local_read(mid) || std::ranges::find(out.remove, i) != out.remove.end())
                continue;
            return;
        }
        std::string description{static_cast<char>(query), static_cast<char>(split)};
        pack(at, "hp_local_join_query", std::move(out.slots), description, out.remove);
    }
};
} // namespace

// A private, single-field focus never needs to escape as a view.
// Retain the read and update at their original positions on either
// side of the callback. Any other use keeps the full path semantics.
void field_updates(const ir::Function& fn, Steps& steps) {
    const auto& code = fn.code;
    for (size_t i = 0; i + 3 < code.size(); ++i) {
        if (code[i].target != "hp_view" || code[i + 1].target != "hp_focus" ||
            code[i + 2].target != "hp_read_view")
            continue;
        const auto& focus = code[i + 1];
        const auto& read = code[i + 2];
        const auto& name = focus.args[2];
        if (focus.args[0].id() != code[i].result || focus.args[1].kind != K::null || name.kind != K::string ||
            name.text.empty() || name.text.find('\0') != name.text.npos || read.args[0].id() != focus.result)
            continue;
        size_t uses = 0, end = 0;
        bool straight = true;
        for (size_t j = i + 1; j < code.size(); ++j) {
            const auto& op = code[j];
            if (op.action != Action::call || op.target == "hp_call_now" || op.target == "hp_io_now" ||
                op.target == "hp_perform")
                straight = false;
            if (straight &&
                (op.target == "hp_update" || op.target == "hp_consume_update" ||
                 op.target == "hp_tail_update") &&
                op.args[0].id() == focus.result && op.args[1].id() == read.args[1].id())
                end = j;
            for (const auto& arg : op.args)
                if (arg.kind == K::value && (arg.id() == code[i].result || arg.id() == focus.result))
                    ++uses;
        }
        if (uses != 3 || !end)
            continue;
        steps[i].mode = steps[i + 1].mode = Mode::skip;
        auto& get = steps[i + 2] = Step("field", read);
        get.args = {read.args[1], Arg::imm(name.text.size()), name};
        auto& put = steps[end] = Step("replace", code[end]);
        put.args = {read.args[1], code[end].args[2], name};
    }
}

unsigned group_values(const ir::Function& fn, Steps& steps, ByteClasses& classes) {
    Groups groups(fn, steps);
    for (size_t i = steps.size(); i-- > 0;) {
        if (steps[i].helper == "hp_local_join")
            groups.spans(i);
        else if (steps[i].helper == "hp_local_pack_bytes")
            groups.borrow(i);
        else if (steps[i].helper == "hp_local_cut" || steps[i].helper == "hp_local_segment_text") {
            if (!groups.parts(i) && steps[i].helper == "hp_local_segment_text")
                groups.split(i);
        } else if (steps[i].helper == "hp_local_rule_p" || steps[i].helper == "hp_local_rule_pp")
            groups.closure(i);
        else if (steps[i].helper == "hp_local_union")
            groups.overlay(i);
        else if (steps[i].helper == "hp_local_same" || steps[i].helper == "hp_local_different")
            groups.classification(i);
        else if (steps[i].helper == "hp_local_member")
            groups.choices(i);
        else if (steps[i].helper == "hp_local_where" || steps[i].helper == "hp_local_lookup" ||
                 steps[i].helper == "hp_local_positions")
            groups.search(i);
        else if (steps[i].helper == "hp_local_record") {
            groups.fields(i);
            if (steps[i].mode == Mode::invoke && steps[i].args[0].kind == K::value) {
                steps[i].mode = Mode::alias;
                steps[i].helper.clear();
            }
        } else if (steps[i].helper == "hp_local_length")
            groups.count(i);
        else if (steps[i].helper == "hp_local_each")
            groups.selected_each(i);
        else if (steps[i].helper == "hp_local_select")
            groups.dimension(i);
        else if (steps[i].helper == "hp_local_probe_exists" || steps[i].helper == "hp_local_probe_value")
            groups.probe(i);
        groups.observe(i);
    }
    WindowPlanner windows{steps, groups.definitions, groups.region, groups.uses};
    for (size_t i = steps.size(); i-- > 0;)
        if (steps[i].helper == "hp_local_decode" || steps[i].helper == "hp_local_select")
            windows.fold(i);
    groups.edges();
    const auto classified = byte_filters(fn, steps, classes, groups.definitions, groups.region, groups.uses);
    for (size_t i = 0; i < steps.size(); ++i) {
        if (steps[i].helper == "hp_local_parts" || steps[i].helper == "hp_local_text_parts")
            groups.finish_parts(i);
        groups.match_parts(i);
        groups.membership(i);
        groups.split_result(i);
    }
    group_intervals(steps, groups.definitions, groups.region, groups.uses);
    return classified;
}
} // namespace hap::x64::value_code
