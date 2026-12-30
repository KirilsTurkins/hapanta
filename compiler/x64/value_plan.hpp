#pragma once

#include "x64/continuations.hpp"
#include "common/value_word.hpp"
#include <map>
#include <span>

namespace hap::x64::value_code {
using rt::transient::Word;

// A compact mask is either an immediate flag or a transient descriptor
// for a positional flag vector. A mask never denotes an ordinary handle.
enum class Tag { unknown, mask, flag, integer, fixed, byte, index, form, unit };

struct CallInfo {
    static constexpr unsigned first = 1, second = 2, third = 4, space = 8;
    unsigned inputs = first | second | third | space;
    Tag result = Tag::unknown;
    bool leaf = false;
};
CallInfo call_info(std::string_view name);
Word immediate_literal(const ir::Instruction& op);

// A guarded result has exactly the same possible kinds as the ordinary
// helper. The guard selects a short instruction sequence on common input
// tags. Unmatched arguments still enter the same helper at this step.
struct Guarded {
    enum Kind : uint8_t {
        none,
        identity,
        compare,
        interval,
        arithmetic,
        byte_query,
        mapped_stream,
        logical,
        truth,
        size,
        rank,
        axis_count,
        empty,
        open,
        count,
        field,
        utf8_length,
        scalar_check,
        spelling,
        byte_slice,
        choices,
        projection,
        literal_element,
        digits,
        digit_query,
        checked_digits,
        element
    };
    Kind kind = none;
    // The full primitive needs a constant in RDX. The guarded
    // path reads the pool directly or encodes the constant itself.
    constexpr bool deferred_second() const {
        return kind == interval || kind == choices;
    }
    constexpr bool pair_guard() const {
        return !operand && (kind == compare || kind == arithmetic || kind == identity);
    }
    // Bit 8*b+a accepts exactly this pair of low tags. Ordered and
    // arithmetic instructions require equal signed or byte layouts.
    // Identity compares any two fully encoded primitives by their bits.
    static constexpr Word pairs(Kind k) {
        using namespace rt::transient;
        constexpr Word scalar_tags[]{number_tag, byte_tag, fixed_tag, index_tag, no & mask};
        Word bits = 0;
        for (auto a : scalar_tags)
            for (auto b : scalar_tags)
                if (k == identity || (a == b && (a == number_tag || a == fixed_tag || a == byte_tag)))
                    bits |= Word{1} << (8 * b + a);
        return bits;
    }
    bool observation() const {
        return kind == size || kind == rank || kind == axis_count || kind == empty || kind == open ||
               kind == count || kind == field || kind == utf8_length || kind == element ||
               kind == literal_element || kind == projection;
    }
    // For an interval a nonzero operand proves the input already
    // has the exact signed representation of the endpoints.
    // For logical operations this is the set of inputs needing a
    // full flag check, or zero when both are already known masks.
    // A digit query stores radix minus one in operand and the byte
    // offset in tag, leaving the original predicate arguments intact.
    uint8_t operand = 0, tag = 0, condition = 0;
    // A validated byte span may still be a borrowed handle. Only
    // concrete views allow a consumer to dereference the input directly.
    enum class View : uint8_t { unknown, bytes, text, words, pieces, byte_span };
    View view = View::unknown;
    bool known_view() const {
        return view != View::unknown && view != View::byte_span;
    }
};

// Storage describes the direct entry only. For a captured call the
// dynamic alternative must check the representation before rejoining
// a caller that used the direct entry's result tag.
enum class ReturnStorage : uint8_t { inspect, reset, records, mixed_records, unchanged };
struct ReturnInfo {
    ReturnStorage storage = ReturnStorage::inspect;
    Tag tag = Tag::unknown;
};

struct ByteFilter;
struct Step {
    CallInfo call;
    Guarded guarded;
    enum class Entry : uint8_t { dispatch, closed, captured };
    Entry entry = Entry::dispatch;
    bool in_wrapper = false;
    bool proved_form = false;
    bool depth_checked = false;
    // One-based frame index. A repeated call reloads the selector
    // proof, while the first call writes it on both control paths.
    unsigned selection_slot = 0;
    bool reuse_selection = false;
    bool private_rule = false;
    // Interned in the program's ByteClasses for the entire emission.
    const ByteFilter* byte_filter = nullptr;
    CallPattern pattern = CallPattern::other;
    ReturnInfo output;
    enum class Mode {
        invoke,
        constant,
        vector_literal,
        alias,
        capture,
        decline,
        branch,
        skip,
        scalar,
        byte_test,
        gather,
        record,
        join,
        self,
        budget,
        guarded_env,
        offset,
        partition,
        assert_true
    };
    Mode mode = Mode::decline;
    bool pure_tail() const {
        return helper == "hp_local_repeat" || helper == "hp_local_carry";
    }
    bool moves_arguments() const {
        return helper == "hp_local_carry" || (helper == "hp_local_recur" && args[4].bits);
    }
    bool frame_read() const {
        return mode == Mode::self || mode == Mode::budget || mode == Mode::guarded_env ||
               mode == Mode::assert_true;
    }
    Word literal = 0;
    // An existence test can define a second SSA result for the payload.
    // Its lifetime begins here, even if the use is behind a guard.
    ir::Id payload = 0;
    uint16_t recovery = 0;
    uint8_t condition = 0;
    uint8_t field_slot = 0;
    bool test_only = false;
    bool mask_test() const {
        return test_only && (guarded.kind == Guarded::compare || guarded.kind == Guarded::byte_query ||
                             guarded.kind == Guarded::choices || guarded.kind == Guarded::logical);
    }
    std::string helper;
    std::optional<Continuation> continuation;
    std::array<ir::Arg, 6> args;
    // Small constructors use the helper ABI's two register arguments
    // and up to two extra words. Argument 2 holds the key descriptor.
    const ir::Arg& member(size_t i) const {
        return args.at(i < 2 ? i : i + 2);
    }
    // The logical SSA inputs of a recovery point or group descriptor.
    // assign() changes only these bytes to physical stack indices.
    std::span<char> inputs() {
        if (continuation)
            return continuation->slots();
        if (mode == Mode::gather)
            return std::span(args[1].text).first(args[2].bits);
        return {};
    }
    explicit Step(Word bits = 0) : mode(bits ? Mode::constant : Mode::decline), literal(bits) {}
    Step(Mode mode_, const ir::Instruction& op) : mode(mode_), args(op.args) {}
    Step(std::string_view name, const ir::Instruction& op)
        : mode(Mode::invoke), helper("hp_local_" + std::string(name)), args(op.args) {}
};

using Entries = std::map<std::string, std::string, std::less<>>;
using Steps = std::vector<Step>;
enum class Context { closed, captured, recursive, assertion, checked };
struct Destination {
    Context context;
    CallPattern pattern;
    ReturnInfo output;
};
using Known = std::map<std::string, Destination, std::less<>>;

class Leaves {
    struct Leaf {
        const ir::Function* fn;
        Steps steps;
    };
    std::map<std::string, Leaf, std::less<>> entries;

  public:
    void remember(const ir::Function& fn, const Steps& steps, const Known& known);
    unsigned expand(const ir::Function& fn, Steps& steps, ir::Function& body) const;
};

class ByteClasses;
unsigned match_byte_slices(const ir::Function& fn, Steps& steps);
unsigned check_digits(const ir::Function& fn, Steps& steps);
void group_intervals(Steps& steps, std::span<const size_t> definitions, std::span<const size_t> regions,
                     std::span<const unsigned> uses);
unsigned group_values(const ir::Function& fn, Steps& steps, ByteClasses& classes);
unsigned byte_filters(const ir::Function& fn, Steps& steps, ByteClasses& classes,
                      std::span<const size_t> definitions, std::span<const size_t> regions,
                      std::span<const unsigned> uses);
struct Projections {
    unsigned fields = 0, matches = 0, searches = 0, arguments = 0, inspections = 0, branches = 0;
};
unsigned scalar_searches(Steps& steps, std::span<const size_t> origins);
Projections project_records(const ir::Function& fn, Steps& steps);
void field_updates(const ir::Function& fn, Steps& steps);
void remember(Known& known, const ir::Function& fn);
bool prune(const ir::Function& fn, Steps& steps);
Steps plan(const ir::Function& fn, const Entries& entries, const Known& known, unsigned batch);

// Slots zero through three hold the region, environment and arguments.
// Each transient result either lives in RAX, has a stack home for its
// last use or has been replaced by a constant or an earlier value.
struct Homes {
    std::vector<unsigned> slot;
    std::vector<unsigned> reg;
    std::vector<unsigned> preserved;
    std::array<bool, 4> incoming{};
    unsigned assignments = 0;
    unsigned count = 4;
    size_t elided = 0;
    size_t reused = 0;
    size_t bindings = 0;
    unsigned selections = 0;
    size_t forwarded = 0;
    // A non-negative byte offset is a read from the immutable
    // environment. A checkpoint or a group still needs a real slot.
    std::vector<int> capture;
    unsigned direct = 0;
    bool keep_env = false, keep_space = false;
    ReturnInfo output;
};
void place_values(const ir::Function& fn, Steps& steps, const std::vector<size_t>& last,
                  const std::vector<bool>& saved, Homes& homes);
Homes assign(const ir::Function& fn, Steps& steps);
} // namespace hap::x64::value_code
