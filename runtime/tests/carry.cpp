#include "common/value_restart.hpp"
#include "values/space.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
using namespace hap::rt::transient;

void check(bool good) {
    if (!good)
        throw std::runtime_error("invalid tail carry");
}

void bounds() {
    auto bytes = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    space.bytes = bytes.get();
    // The parent owns almost all scratch, including an older payload.
    auto data = space.take<char>(8);
    std::memcpy(data, "abcdefgh", 8);
    auto old = space.put(Layout::bytes, data, 8);
    const auto mark = space.cursor = Space::capacity - minimum_batch;
    const auto one = space.put(Layout::flags, data, 0, 1);
    check(!compact_tail(space, one, one, mark));

    auto young = space.take<char>(10);
    std::memcpy(young, "longerName", 10);
    auto owned = space.put(Layout::text, young, 10);
    auto view = space.put(Layout::bytes, data + 2, 4, 1);
    auto part = space.put(Layout::text, data + 1, 3, 1);
    auto row = space.take<Field>(9);
    row[0] = Field({young, 3}, view);
    row[1] = Field("moreKeys", old);
    row[2] = Field("tail", part);
    auto small = space.put(Layout::fields, row, 3, 1);
    auto large = space.put(Layout::fields, row, 9);
    auto entry = space.take<Field>();
    auto other = space.put(Layout::fields, entry, 1);
    space.cursor = Space::capacity;
    auto reject = [&](Word left, Word right) {
        check(!compact_tail(space, left, right, mark));
        check(space.cursor == Space::capacity && contents(*node_of(owned)) == "longerName");
        check(row[0].key() == "lon" && row[1].value == old && row[2].value == part);
    };
    reject(small, large);
    reject(owned, small);
    *entry = Field("value", owned);
    reject(small, other);
    *entry = Field({young, 10}, yes);
    reject(small, other);
    *entry = Field("value", small);
    reject(other, view);

    auto moved = compact_tail(space, small, view, mark);
    check(moved && space.cursor <= mark + minimum_batch / 2);
    // Reuse every released byte before observing either operand.
    std::memset(space.bytes + space.cursor, 0, Space::capacity - space.cursor);
    check(contents(*node_of(moved->right)) == "cdef" && !node_of(moved->right)->auxiliary);
    auto fields = object(moved->left, Layout::fields);
    check(fields && fields->size == 3 && !fields->auxiliary);
    auto out = static_cast<const Field*>(fields->data);
    check(out[0].key() == "lon" && contents(*node_of(out[0].value)) == "cdef");
    check(out[1].key() == "moreKeys" && out[1].value == old && contents(*node_of(old)) == "abcdefgh");
    check(out[2].key() == "tail" && contents(*node_of(out[2].value)) == "bcd");

    auto flags = space.put(Layout::flags, space.bytes + mark, 0, 1);
    space.cursor = Space::capacity;
    auto same = compact_tail(space, flags, flags, mark);
    check(same && same->left == same->right);
    auto empty = object(same->left, Layout::flags);
    check(empty && !empty->auxiliary && contents(*empty).empty());
}
} // namespace

int main() try {
    bounds();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
