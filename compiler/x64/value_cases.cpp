#include "x64/value_cases.hpp"
#include "x64/value_access.hpp"
#include "common/value_node.hpp"
#include "common/value_field.hpp"
#include <cstring>
#include <stdexcept>
#include <algorithm>

namespace hap::x64::value_code {
using namespace rt::transient;
namespace {
using A = ir::Action;
using K = ir::Arg::Kind;
using Mode = Step::Mode;

bool candidate(const Step& step) {
    return step.mode == Mode::invoke && step.test_only && !step.continuation && !step.in_wrapper &&
           !step.payload && step.entry == Step::Entry::dispatch && step.guarded.kind == Guarded::spelling &&
           step.guarded.operand <= 16 &&
           (step.guarded.tag == static_cast<uint8_t>(Layout::text) ||
            step.guarded.tag == static_cast<uint8_t>(Layout::bytes)) &&
           step.args[0].kind == K::value && step.args[1].kind == K::address &&
           step.args[1].bits == object_tag &&
           ((step.helper == "hp_local_same" && step.condition == 0x84) ||
            (step.helper == "hp_local_different" && step.condition == 0x85));
}
} // namespace

// Follow only the unequal edge. test_only already proves that the
// flag has no observer other than this decision. No work on the miss
// path can move across a test, including a request or a saved value.
// The original control flow remains intact for all other entries.
std::vector<SpellingCase> spelling_cases(const ir::Function& fn, const Steps& steps) {
    std::vector<SpellingCase> result;
    if (std::ranges::count_if(steps, candidate) < 2)
        return result;
    std::map<std::string_view, size_t> labels;
    for (size_t i = 0; i < steps.size(); ++i)
        if (fn.code[i].action == A::label)
            labels.emplace(fn.code[i].target, i);
    auto next = [&](size_t i) {
        while (i < steps.size() && steps[i].mode == Mode::skip && fn.code[i].action == A::call)
            ++i;
        return i;
    };
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& start = steps[i];
        if (!candidate(start))
            continue;
        const auto base = result.size();
        size_t test = i;
        while (test < steps.size()) {
            const auto& step = steps[test];
            if (!candidate(step) || step.guarded.tag != start.guarded.tag ||
                step.args[0].id() != start.args[0].id() || fn.code[test].action != A::call)
                break;
            auto at = next(test + 1);
            if (at == steps.size() || steps[at].mode != Mode::branch)
                break;
            const auto& decision = fn.code[at];
            const auto action = decision.action;
            const auto condition =
                steps[at].condition ^ (action == A::jump_unless || action == A::exit_unless);
            if (action == A::jump_if || action == A::jump_unless) {
                auto dest = labels.find(decision.target);
                if (condition != 0x85 || dest == labels.end() || dest->second <= at)
                    break;
                result.push_back({test, at});
                test = next(dest->second + 1);
            } else if ((action == A::exit_if || action == A::exit_unless) && condition == 0x84) {
                result.push_back({test, at});
                test = next(at + 1);
            } else
                break;
        }
        auto count = result.size() - base;
        if (count == 1)
            result.pop_back();
        else if (count) {
            result[base].count = count;
            i = result.back().decision;
        }
    }
    return result;
}

namespace {
// The fallback uses the ordinary packed field codes. For an inline
// membership test the short bytes occupy the code itself. A longer
// spelling immediately follows it. Keep offsets into that one image.
template <class Item> bool visit_choices(const Step& step, Item item) {
    const auto& names = step.args[1];
    const auto& count = step.args[2];
    if (names.kind != K::string || count.kind != K::immediate || !count.bits || count.bits > 8)
        return false;
    size_t cursor = 0;
    for (size_t i = 0; i < count.bits; ++i) {
        if (names.text.size() - cursor < sizeof(Word))
            return false;
        Word code;
        std::memcpy(&code, names.text.data() + cursor, sizeof(code));
        const auto size = field_size(code);
        const bool extra = (code & full_name) != 0;
        if (size > 16 || extra != (size > short_name))
            return false;
        const auto offset = cursor + (extra ? sizeof(Word) : 0);
        cursor += sizeof(Word) + (extra ? size : 0);
        if (cursor > names.text.size() ||
            field_code(std::string_view(names.text).substr(offset, size)) != code)
            return false;
        item(static_cast<uint8_t>(size), offset);
    }
    return cursor == names.text.size();
}
} // namespace

bool short_choices(const Step& step) {
    return visit_choices(step, [](uint8_t, size_t) {});
}

struct Access::WordTest {
    uint8_t length;
    const std::string* symbol;
    size_t offset;
    std::optional<size_t> hit;
};

// RCX is the tagged subject. Keep both representation misses out
// of line. For a membership test every hit rejoins with ZF set and
// every miss with ZF clear. A chain of cases has separate destinations
// for the hits. Both preserve source order within each length.
std::vector<size_t> Access::compare_words(const Guarded& source, std::span<WordTest> words, bool membership) {
    constexpr uint8_t size_byte = static_cast<uint8_t>(offsetof(Node, size) - object_tag);
    auto fallback = check_span(source);
    std::array<std::vector<WordTest*>, 17> bins;
    std::vector<uint8_t> lengths;
    for (auto& c : words) {
        auto n = c.length;
        if (bins.at(n).empty())
            lengths.push_back(n);
        bins[n].push_back(&c);
    }
    std::vector<size_t> misses;
    auto on_equal = [&](WordTest* c) {
        if (!membership || c->length != lengths.back() || c != bins[c->length].back())
            c->hit = branch(0x84);
    };
    for (const auto n : lengths) {
        emit({0x83, 0x79, size_byte, n});
        if (!n) {
            for (auto* c : bins[0])
                on_equal(c);
            continue;
        }
        auto unequal = branch(0x85);
        span_address(source);
        // At most two in-bounds loads cover all bytes. A partial
        // final word overlaps the first. Keep both in RDX and R10.
        const auto width = n >= 8 ? 8 : n >= 4 ? 4 : n >= 2 ? 2 : 1;
        auto prefix = [&](bool high) {
            if (width == 2)
                byte(0x66);
            if (width == 8 || high)
                byte((width == 8 ? 0x48 : 0x40) | (high ? 4 : 0));
        };
        auto read = [&](uint8_t offset) {
            prefix(offset != 0);
            byte(width == 1 ? 0x8a : 0x8b);
            if (offset)
                emit({0x50, offset});
            else
                byte(0x10);
        };
        read(0);
        if (n != width)
            read(static_cast<uint8_t>(n - width));
        for (auto* c : bins[n]) {
            auto compare = [&](uint8_t offset) {
                prefix(offset != 0);
                emit({static_cast<uint8_t>(width == 1 ? 0x3a : 0x3b), 0x15});
                image.reference(obj::Area::text, *c->symbol, obj::Fixup::rel32,
                                obj::checked(c->offset + offset));
            };
            compare(0);
            if (n != width) {
                auto mismatch = branch(0x85);
                compare(static_cast<uint8_t>(n - width));
                on_equal(c);
                here(mismatch);
            } else
                on_equal(c);
        }
        if (n != lengths.back())
            misses.push_back(branch(0));
        here(unequal);
    }
    for (auto jump : misses)
        here(jump);
    return fallback;
}

void Access::dispatch_spellings(const Steps& steps, std::span<SpellingCase> run) {
    std::vector<WordTest> words;
    words.reserve(run.size());
    for (const auto& item : run) {
        const auto& step = steps[item.test];
        words.push_back({step.guarded.operand, &step.args[1].text, sizeof(Node), {}});
    }
    auto fallback = compare_words(steps[run.front().test].guarded, words, false);
    for (size_t i = 0; i < run.size(); ++i)
        run[i].hit = words[i].hit;
    run.back().miss = branch(0);
    for (auto at : fallback)
        here(at);
}

void Access::choices(const Step& step) {
    const auto symbol = image.string(step.args[1].text);
    std::vector<WordTest> words;
    if (!visit_choices(
            step, [&](uint8_t length, size_t offset) { words.push_back({length, &symbol, offset, {}}); }))
        throw std::logic_error("invalid inline membership table");
    auto fallback = compare_words(step.guarded, words, true);
    for (const auto& key : words)
        if (key.hit)
            here(*key.hit);
    if (!step.test_only) {
        emit({0x0f, 0x94, 0xc0, 0x0f, 0xb6, 0xc0, 0x8d, 0x04, 0xc5});
        word(no);
    }
    if (!fallback.empty())
        slow.push_back({&step, std::move(fallback), bytes.size()});
}
} // namespace hap::x64::value_code
