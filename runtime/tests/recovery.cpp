#include "values/publication.hpp"
#include "values/entry.hpp"
#include "values/invocation.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
using namespace hap::rt;
using namespace hap::rt::transient;

void check(bool good) {
    if (!good)
        throw std::runtime_error("invalid recovery cost");
}

struct Trial {
    std::unique_ptr<std::byte[]> data = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    Trial() {
        space.bytes = data.get();
    }

    Word wrap(Word x) {
        auto slot = space.take<Word>();
        *slot = x;
        return space.put(Layout::box, slot, 1);
    }
    Word pair(Word a, Word b, uint16_t link = 0) {
        auto fields = space.take<Field>(2);
        fields[0] = Field("a", a);
        fields[1] = Field("b", b);
        return space.put(Layout::fields, fields, 2, link);
    }
    void verify(Word x, unsigned allowance, bool can) {
        auto left = allowance;
        auto expected = publish(x, 0, left);
        check(bool(expected) == can);
        // Check the cold and the cached paths against actual publication.
        for (int i = 0; i < 2; ++i) {
            auto have = allowance;
            check(recoverable(space, x, have) == can);
            if (can)
                check(have == left);
        }
    }
};

// Include ordinary arena allocations alongside scratch descriptors.
// A decline must free both before an ordinary retry can start.
Word speculative(Word mode, Word, Word right, Space* space) {
    auto owner = keep(text(std::string(65536, 'w')));
    auto result = space->span(Layout::text, string(*owner));
    if (mode == no)
        return 0;
    if (mode == nothing)
        throw std::invalid_argument("declined primitive");
    return mode == yes ? result : right;
}

void retry() {
    Scope scope;
    auto caller = keep(text("caller"));
    auto height = arena.values.size();
    Trial trial;
    auto& space = trial.space;
    {
        PureCall call(space, borrow(caller));
        for (size_t i = 0; i < 128; ++i) {
            check(!call.run(speculative, no, 0, borrow(caller)));
            check(!space.cursor && arena.values.size() == height);
        }
        auto answer = call.run(speculative, yes, 0, borrow(caller));
        auto view = object(answer, Layout::text);
        check(view && contents(*view).size() == 65536 && contents(*view).back() == 'w');
        check(arena.values.size() == height + 1);
    }
    check(!space.depth && !space.self);
    height = arena.values.size();
    for (auto mode : {no, nothing}) {
        check(!attempt(speculative, caller, mode, nullptr, caller, false));
        check(arena.values.size() == height && string(*caller) == "caller");
    }
    auto success = attempt(speculative, caller, yes, nullptr, caller, false);
    check(success && *success && string(**success) == std::string(65536, 'w'));
}
void trees() {
    Trial t;
    Word x = number_word(1);
    unsigned count = 1;
    for (unsigned n = 1; n <= 6; ++n) {
        x = t.pair(x, x);
        count = 1 + 2 * count;
        t.verify(x, count - 1, false);
        t.verify(x, count, true);
        const auto cost = RecoveryCost::read(node_of(x)->auxiliary);
        check(cost.visits == count && cost.depth == n);
        check(!t.space.linked<Word>(node_of(x)->auxiliary));
    }
    // The top-level request check must not change either component
    // of the budget charged when this tree is used at another depth.
    reinterpret_cast<Node*>(x - object_tag)->auxiliary |= RecoveryCost::concrete;
    t.verify(x, count - 1, false);
    t.verify(x, count, true);
    auto exact = t.wrap(x);
    t.verify(exact, 128, true);
    t.verify(exact, 127, false);
    t.verify(t.wrap(exact), 128, false);
    t.verify(t.pair(x, x), 128, false);
    auto left = 128u;
    check(recoverable(t.space, x, left) && left == 1);
    check(!recoverable(t.space, x, left));

    auto depth = number_word(2);
    for (unsigned i = 1; i <= 16; ++i) {
        depth = t.wrap(depth);
        t.verify(depth, 128, true);
        check(RecoveryCost::read(node_of(depth)->auxiliary).depth == i);
    }
    t.verify(t.wrap(depth), 128, false);
    t.verify(t.pair(yes, depth), 128, false);
    check(!recoverable(t.space, wildcard, left));
}
void witnesses() {
    Trial t;
    auto text = t.space.put(Layout::text, "a", 1);
    auto entry = t.pair(text, text);
    auto cells = t.space.take<Word>(2);
    cells[0] = cells[1] = entry;
    auto empty = t.space.put(Layout::rows, cells, 0);
    t.verify(empty, 3, false);
    t.verify(empty, 4, true);
    t.verify(t.space.put(Layout::rows, cells, 2), 7, true);
    auto boxed = t.wrap(entry);
    auto items = t.space.take<Word>(2);
    items[0] = items[1] = boxed;
    auto parts = t.space.take<Boxes>();
    *parts = {items, boxed};
    auto values = t.space.put(Layout::boxes, parts, 2);
    t.verify(values, 12, false);
    t.verify(values, 13, true);
    t.verify(t.space.put(Layout::boxes, parts, 0), 5, true);
    auto none = t.space.take<Boxes>();
    *none = {nullptr, 0};
    t.verify(t.space.put(Layout::boxes, none, 0), 1, true);
    auto bad = t.space.take<Boxes>();
    *bad = {nullptr, wildcard};
    t.verify(t.space.put(Layout::boxes, bad, 0), 128, false);
    auto form = t.space.take<Word>();
    *form = form_word(Kind::integer);
    t.verify(t.space.put(Layout::vector_form, form, 1), 1, true);
    auto nested = t.space.take<Word>();
    *nested = entry;
    t.verify(t.space.put(Layout::vector_form, nested, 1), 128, false);
}
void ownership() {
    Trial t;
    // The same layout can occur in an immutable object section.
    static constexpr Word word = number_word(10);
    static constexpr Node literal(Layout::box, 1, &word);
    auto external = reinterpret_cast<Word>(&literal) | object_tag;
    t.verify(external, 2, true);
    check(!literal.auxiliary);
    auto linked = t.pair(external, yes, Space::link(0));
    t.verify(linked, 4, true);
    check(node_of(linked)->auxiliary == Space::link(0));

    auto mark = t.space.cursor;
    auto old = t.wrap(yes);
    t.verify(old, 128, true);
    check(node_of(old)->auxiliary);
    t.space.cursor = mark;
    auto reused = t.wrap(wildcard);
    check(reused == old && !node_of(reused)->auxiliary);
    t.verify(reused, 128, false);
    check(!node_of(reused)->auxiliary);
    for (auto k : {Layout::forward, Layout::slots, Layout::closure, Layout::range, Layout::byte_matrix}) {
        auto bad = t.space.put(k, nullptr, 1);
        t.verify(t.pair(yes, bad), 128, false);
    }
}
} // namespace
int main() try {
    retry();
    trees();
    witnesses();
    ownership();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
