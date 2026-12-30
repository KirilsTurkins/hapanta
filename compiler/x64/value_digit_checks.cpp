#include "x64/value_reads.hpp"
#include "x64/byte_class.hpp"
#include "ir/byte_set.hpp"

namespace hap::x64::value_code {
namespace {
using namespace ir;
using namespace rt::transient;
using Mode = Step::Mode;
using K = Arg::Kind;

bool byte_query(const Step& step) {
    return step.mode == Mode::invoke &&
           (step.helper == "hp_local_byte_query" || step.helper == "hp_local_byte_reduce") &&
           step.args[4].kind == K::immediate && step.args[1].kind == K::value;
}

// Decode only on the success edge of a matching validation. The
// original byte predicate and original decoder are both kept as slow
// paths. No invalid input observes a speculative integer.
class DigitChecks {
    const Function& fn;
    Steps& steps;
    std::vector<size_t> definitions;
    std::vector<unsigned> uses;
    struct Target {
        size_t label, incoming;
    };
    std::map<std::string_view, Target> targets;

    std::optional<Word> constant(const Arg& arg) const {
        if (arg.kind == K::immediate)
            return arg.bits;
        if (arg.kind == K::value) {
            const auto index = definitions.at(arg.id());
            if (index < steps.size() && steps[index].mode == Mode::constant)
                return steps[index].literal;
        }
        return {};
    }
    static bool byte(Word x) {
        return (x & mask) == byte_tag && x <= byte_word(255);
    }
    // A mapped or compound filter uses a placeholder threshold.
    // Always reconstruct its *whole* truth set before comparing it.
    bool equivalent(const Step& step, ByteQuery query, unsigned base, unsigned offset) const {
        ByteSet truth;
        if (auto filter = step.byte_filter) {
            if (auto range = std::get_if<ByteClass>(&filter->pattern)) {
                for (unsigned x = 0; x < 256; ++x)
                    truth[x] = static_cast<uint8_t>((x & range->keep) - range->first) < range->length;
            } else {
                const auto& bits = std::get<ByteBitmap>(filter->pattern);
                for (unsigned x = 0; x < 256; ++x)
                    truth[x] = (bits[x / 8] >> (x % 8)) & 1;
            }
        } else {
            auto level = constant(step.args[0]);
            if (!level || !byte(*level))
                return false;
            truth = byte_test(query.test, static_cast<uint8_t>(*level >> 3));
        }
        for (unsigned x = 0; x < 256; ++x) {
            const bool valid = x - offset < base;
            if (truth[x] != (query.use == ByteUse::all ? valid : !valid))
                return false;
        }
        return true;
    }

    bool single(size_t i) const {
        auto id = fn.code[i].result;
        return id && uses.at(id) == 1;
    }
    static bool input(const Arg& arg, Id id) {
        return arg.kind == K::value && arg.id() == id;
    }
    // Target labels in the verified graph have forward predecessors.
    // An earlier entry could reach the decode without the check.
    size_t success(size_t at, bool valid) const {
        const auto& op = fn.code[at];
        const bool take = op.action == Action::jump_if || op.action == Action::exit_if;
        const bool jump = op.action == Action::jump_if || op.action == Action::jump_unless;
        if (!jump && op.action != Action::exit_if && op.action != Action::exit_unless)
            return steps.size();
        if (take != valid)
            return at + 1;
        if (jump) {
            auto it = targets.find(op.target);
            if (it != targets.end() && it->second.incoming == at) {
                // A later edge from an intervening label could have
                // entered the rejected arm without evaluating the query.
                for (auto k = at + 1; k < it->second.label; ++k)
                    if (fn.code[k].action == Action::label)
                        return steps.size();
                return it->second.label + 1;
            }
        }
        return steps.size();
    }

  public:
    DigitChecks(const Function& f, Steps& s)
        : fn(f), steps(s), definitions(fn.values + 1, s.size()), uses(fn.values + 1) {
        ForwardEdges edges;
        for (size_t i = 0; i < steps.size(); ++i) {
            const auto& op = fn.code[i];
            auto first = edges.before(i, op);
            if (op.action == Action::label)
                targets.emplace(op.target, Target{i, first});
            if (op.result)
                definitions.at(op.result) = i;
            auto& step = steps[i];
            if (step.mode == Mode::skip)
                continue;
            for (const auto& arg : step.args)
                if (arg.kind == K::value)
                    ++uses.at(arg.id());
            for (auto id : step.inputs())
                ++uses.at(static_cast<uint8_t>(id));
        }
    }

    bool fuse(size_t i) {
        auto& step = steps[i];
        if (!byte_query(step) || !single(i))
            return false;
        auto query = ByteQuery::read(step.args[4].bits);
        if (!query.valid() || (query.use != ByteUse::all && query.use != ByteUse::any))
            return false;
        auto data = step.args[1].id();
        auto source = definitions.at(data);
        if (source < i) {
            const auto& check = steps[source];
            if (check.helper == "hp_local_mapped_stream" || check.helper == "hp_local_byte_stream") {
                const auto& stream = check.args[check.helper == "hp_local_mapped_stream" ? 1 : 0];
                if (stream.kind != K::value)
                    return false;
                data = stream.id();
            }
        }
        const auto id = fn.code[i].result;
        auto guard = i + 1;
        bool invert = false;
        if (guard < steps.size() && steps[guard].mode == Mode::invoke &&
            steps[guard].helper == "hp_local_not" && input(steps[guard].args[1], id) && single(guard)) {
            invert = true;
            ++guard;
        }
        if (guard + 1 >= steps.size() || steps[guard].mode != Mode::invoke ||
            steps[guard].helper != "hp_local_guard" ||
            !input(steps[guard].args[0], fn.code[guard - 1].result) || !single(guard) ||
            !input(steps[guard + 1].args[0], fn.code[guard].result))
            return false;
        const bool valid = (query.use == ByteUse::all) != invert;
        auto at = success(guard + 1, valid);
        while (at < steps.size() && fn.code[at].action == Action::call &&
               (steps[at].mode == Mode::constant || steps[at].mode == Mode::skip))
            ++at;
        if (at >= steps.size())
            return false;
        auto& decode = steps[at];
        if (decode.mode != Mode::invoke || decode.helper != "hp_local_decode_digits" ||
            decode.guarded.kind != Guarded::none || !input(decode.args[0], data) ||
            decode.args[2].kind != K::immediate || decode.args[2].bits < 2 || decode.args[2].bits > 256)
            return false;
        const auto base = static_cast<unsigned>(decode.args[2].bits);
        const auto origin = constant(decode.args[1]);
        if (decode.args[1].kind != K::null && (!origin || !byte(*origin)))
            return false;
        const auto offset = static_cast<uint8_t>(origin.value_or(0) >> 3);
        if (!equivalent(step, query, base, offset))
            return false;

        // A short valid input returns the decoded integer in place of
        // the flag. On a miss the unchanged predicate returns a flag.
        // Comparing with the rejecting flag distinguishes both cases.
        step.guarded = {Guarded::digit_query, static_cast<uint8_t>(base - 1), offset};
        if (invert)
            steps[i + 1].mode = Mode::skip;
        auto& test = steps[guard];
        test.mode = Mode::scalar;
        test.helper = valid ? "hp_local_different" : "hp_local_same";
        test.condition = valid ? 0x85 : 0x84;
        test.args = {Arg::value(id), Arg::imm(truth_word(query.use == ByteUse::any))};
        decode.guarded = {Guarded::checked_digits};
        decode.literal = origin.value_or(0);
        decode.args[1] = Arg::value(id);
        return true;
    }
};
} // namespace

unsigned check_digits(const ir::Function& fn, Steps& steps) {
    if (std::ranges::none_of(steps, [](const Step& s) { return s.helper == "hp_local_decode_digits"; }) ||
        std::ranges::none_of(steps, byte_query))
        return 0;
    DigitChecks checks(fn, steps);
    unsigned count = 0;
    for (size_t i = 0; i < steps.size(); ++i)
        count += checks.fuse(i);
    return count;
}
} // namespace hap::x64::value_code
