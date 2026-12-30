#include "values/space.hpp"
#include "common/value_restart.hpp"

namespace hap::rt::transient {
namespace {
// Stage both operands before reclaiming anything. Keep the staging area
// bounded and off the ordinary back edge. Never borrow a younger key,
// payload, projection or append cursor across the rewind.
struct Carry {
    static constexpr unsigned limit = 8;
    static constexpr size_t maximum = sizeof(Node) + limit * (sizeof(Field) + sizeof(Node));

    Word original;
    unsigned count = 0, views = 0;
    Field fields[limit];
    Node spans[limit];

    bool prepare(Word value, const Space& space, size_t mark) {
        original = value;
        if (!space.in_suffix(value, mark))
            return true;
        auto younger = [&](const void* data) {
            const auto offset = reinterpret_cast<Word>(data) - reinterpret_cast<Word>(space.bytes);
            return offset >= mark && offset < space.cursor;
        };
        auto view = [&](unsigned i, const Node& n) {
            if (n.layout != Layout::text && n.layout != Layout::bytes && n.layout != Layout::flags)
                return false;
            const auto bytes = contents(n);
            if (!bytes.empty() && younger(bytes.data()))
                return false;
            spans[i] = Node{n.layout, n.size, bytes.empty() ? "" : bytes.data()};
            views |= 1u << i;
            return true;
        };
        const auto& node = *node_of(value);
        if (node.layout != Layout::fields)
            return view(0, node);
        if (!node.size || node.size > limit)
            return false;
        count = node.size;
        for (unsigned i = 0; i < count; ++i) {
            const auto& f = static_cast<const Field*>(node.data)[i];
            if ((f.code & full_name) && younger(f.name))
                return false;
            if (space.in_suffix(f.value, mark) && !view(i, *node_of(f.value)))
                return false;
            fields[i] = f;
        }
        return true;
    }

    Word install(Space& space) const {
        auto span = [&](unsigned i) {
            const auto& n = spans[i];
            return space.put(n.layout, n.data, n.size);
        };
        if (!count)
            return views ? span(0) : original;
        auto entries = space.take<Field>(count);
        for (unsigned i = 0; i < count; ++i) {
            auto& field = entries[i];
            field = fields[i];
            if (!(field.code & full_name))
                field.name = reinterpret_cast<const char*>(&field.code);
            if (views & (1u << i))
                field.value = span(i);
        }
        return space.put(Layout::fields, entries, count);
    }
};
static_assert(sizeof(TailArguments) + 2 * Carry::maximum <= minimum_batch / 2);
} // namespace

const TailArguments* compact_tail(Space& space, Word a, Word b, size_t mark) {
    // All reservations are word aligned. A successful move leaves at
    // least half of this window free for a new recovery point.
    if (space.cursor < mark || space.cursor - mark < minimum_batch)
        return nullptr;
    Carry left, right;
    if (!left.prepare(a, space, mark) || !right.prepare(b, space, mark))
        return nullptr;
    space.cursor = mark;
    auto args = space.take<TailArguments>();
    args->left = left.install(space);
    args->right = a == b ? args->left : right.install(space);
    return args;
}
} // namespace hap::rt::transient
