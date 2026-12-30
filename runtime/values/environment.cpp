#include "values/entry.hpp"
#include "values/space.hpp"
#include "core/algorithm.hpp"

namespace hap::rt::transient {
// The rule owns its immutable Cells payload for as long as it owns this
// projection. Copies of the rule share both objects. No cached entry
// points at the enclosing Rule, whose address can change on overload.
struct Captures {
    std::vector<Word> words;
    std::vector<Bound> calls;
    std::vector<Node> spans;
    std::unique_ptr<RequestChain> chain;
};

Word captured(const Rule& equation) {
    if (equation.captures)
        return reinterpret_cast<Word>(equation.captures->words.data());
    return borrow(environment(&equation.env));
}

Parameter parameter(const V& pattern, bool needs_form, bool cell) {
    using Test = Parameter::Test;
    if (pattern.kind == Kind::any && !pattern.form && !cell)
        return {needs_form ? Test::form : Test::any};
    if (needs_form)
        return {Test::unsupported};
    if (pattern.kind == Kind::flag && pattern.scalar() && !pattern.form && !cell)
        return {truth(pattern) ? Test::yes : Test::no};
    if (!pattern.form || pattern.kind > Kind::unit)
        return {Test::unsupported};
    if (pattern.scalar())
        return {Test::scalar, pattern.kind};
    if (pattern.shape.size() == 1 && !named(pattern.shape) && pattern.shape[0].length == unknown &&
        pattern.shape[0].variable.empty())
        return {Test::vector, pattern.kind};
    return {Test::unsupported};
}

namespace {
ScalarCell cell(Parameter arg) {
    if (arg.test != Parameter::Test::scalar)
        return ScalarCell::unsupported;
    switch (arg.kind) {
    case Kind::integer:
        return ScalarCell::integer;
    case Kind::u8:
        return ScalarCell::byte;
    case Kind::i64:
        return ScalarCell::fixed;
    case Kind::flag:
        return ScalarCell::flag;
    default:
        return ScalarCell::unsupported;
    }
}

CallPattern match(bool dyad, Parameter left, Parameter right) {
    using Test = Parameter::Test;
    if (left.test == Test::any && right.test == Test::any)
        return dyad ? CallPattern::binary : CallPattern::unary;
    if (dyad) {
        if (left.test == Test::form && right.test == Test::any)
            return CallPattern::form_left;
        return cell_pair(cell(left), cell(right));
    }
    if (right.test == Test::form)
        return CallPattern::form_right;
    if (right.test == Test::scalar && right.kind == Kind::integer)
        return CallPattern::integer;
    if (right.test == Test::scalar && right.kind == Kind::text)
        return CallPattern::text;
    if (right.test == Test::vector && right.kind == Kind::u8)
        return CallPattern::bytes;
    return CallPattern::other;
}

Word project(const V& cell, Captures& data, size_t width) {
    const auto value = borrow(&cell);
    std::string_view bytes;
    if (((cell.kind == Kind::text && text_span(value, bytes)) ||
         (cell.kind == Kind::u8 && byte_span(value, bytes))) &&
        bytes.size() <= UINT32_MAX) {
        // The source is an immutable cell of this very rule. As for
        // bound calls, reserve once before publishing any pointers.
        if (data.spans.empty())
            data.spans.reserve(width);
        auto kind = cell.kind == Kind::text ? Layout::text : Layout::bytes;
        auto& span = data.spans.emplace_back(kind, static_cast<uint32_t>(bytes.size()),
                                             bytes.empty() ? "" : bytes.data());
        return reinterpret_cast<Word>(&span) | object_tag;
    }
    return scalar(value);
}

bool target(const V& fn, Bound& entry) {
    if (fn.kind != Kind::verb || !fn.scalar() || fn.form || !fn.payload)
        return false;
    auto owner = fn.payload->get_if<Closure>();
    if (!owner || !*owner)
        return false;
    const auto& impl = **owner;
    if (impl.prepare || impl.operation || impl.rules.size() != 1 || impl.cases)
        return false;
    const auto& r = impl.rules.front();
    if (r.bytes.kernel) {
        auto kernel = sole_map(&fn, ByteMode::predicate);
        if (!kernel)
            return false;
        entry = Bound{};
        entry.owner = &fn;
        entry.predicate = kernel;
        return true;
    }
    if (!r.value_method || r.residual || r.literal || r.index || r.kernel || r.counter || r.returns.form ||
        r.column_kernel)
        return false;
    auto left = r.dyad ? parameter(r.left, r.lform, r.lcell) : Parameter{};
    auto right = parameter(r.right, r.rform, r.rcell);
    if (left.test == Parameter::Test::unsupported || right.test == Parameter::Test::unsupported)
        return false;
    const auto pattern = r.effect ? CallPattern::other : match(r.dyad, left, right);
    // Word maps have an ordinary scalar equation as well. A failed
    // cell test retains the owner for full lifting and vector dispatch.
    if (r.words && (!r.lcell || !r.rcell || !paired_pattern(pattern)))
        return false;
    entry = Bound{
        &fn,  r.value_method, {captured(r)}, r.dyad,          r.effect,
        left, right,          pattern,       r.request_entry, r.captures ? r.captures->chain.get() : nullptr};
    return true;
}
} // namespace

void bind(Rule& r, Site destination) {
    if (r.env.kind != Kind::any || !r.env.payload)
        return;
    const auto& cells = r.env.get<Cells>();
    auto data = std::make_shared<Captures>();
    data->words.reserve(cells.size());
    for (const auto& cell : cells) {
        Bound call;
        if (target(cell, call)) {
            // Reserve before publishing the first pointer. No subsequent
            // insertion can invalidate its address.
            if (data->calls.empty())
                data->calls.reserve(cells.size());
            auto& entry = data->calls.emplace_back(call);
            data->words.push_back(reinterpret_cast<Word>(&entry) | wildcard);
        } else
            data->words.push_back(project(cell, *data, cells.size()));
    }
    // Resolve only exact, bare request signatures. A typed or delayed
    // target still goes through its own selector and argument checks.
    using Test = Parameter::Test;
    if (destination && data->words.size() == 1 && data->calls.size() == 1 &&
        parameter(r.right, r.rform, r.rcell).test == Test::any &&
        (!r.dyad || parameter(r.left, r.lform, r.lcell).test == Test::any)) {
        const auto& next = data->calls.front();
        if (next.effect && next.dyad == r.dyad && next.left.test == Test::any &&
            next.right.test == Test::any) {
            RequestChain path{&next, destination, 1};
            if (next.chain) {
                path = *next.chain;
                ++path.skipped;
            }
            if (path.skipped < call_depth_limit)
                data->chain = std::make_unique<RequestChain>(path);
        }
    }
    r.captures = std::move(data);
}
} // namespace hap::rt::transient
