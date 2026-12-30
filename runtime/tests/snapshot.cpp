#include "values/snapshot.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
using namespace hap::rt;
using namespace hap::rt::transient;
void check(bool valid) {
    if (!valid)
        throw std::runtime_error("invalid private snapshot");
}

struct Trial {
    std::unique_ptr<std::byte[]> storage = std::make_unique<std::byte[]>(Space::capacity);
    Space space{};
    Trial() {
        space.bytes = storage.get();
    }

    Word cursor(Word n, Word buffer, std::string_view key = "retainedBuffer") {
        auto data = space.take<Field>(2);
        data[0] = Field("n", n);
        data[1] = Field(key, buffer);
        return row(space, data, 2);
    }
};

// The address proves that advancing the offset never copies the bytes.
// Old replies keep their pinned backing after the next replacement.
void buffers(Layout layout) {
    Scope scope;
    Trial t;
    auto& space = t.space;
    Snapshot data(unit());
    std::string input(24576, 'x');
    auto initial = space.span(layout, input);
    data.replace(t.cursor(number_word(1), initial), data.lend(space));
    input.front() = 'y';
    auto first = data.lend(space);
    auto held = field_value(first, "retainedBuffer");
    auto original = contents(*node_of(held));
    check(original.size() == input.size() && original.front() == 'x');
    for (int i = 1; i < 128; ++i) {
        auto previous = data.lend(space);
        auto chunk = field_value(previous, "retainedBuffer");
        check(contents(*node_of(chunk)).data() == original.data());
        check(field_value(previous, "n") == number_word(i));
        data.replace(t.cursor(number_word(i + 1), chunk), previous);
    }
    auto before = data.lend(space);
    data.replace(before, before);
    check(field_value(first, "n") == number_word(1));
    check(field_value(data.lend(space), "n") == number_word(128));

    // No earlier field may be committed if a later one is rejected.
    bool failed = false;
    try {
        data.replace(t.cursor(number_word(129), form_word(Kind::integer)), before);
    } catch (const std::invalid_argument&) {
        failed = true;
    }
    check(failed && field_value(data.lend(space), "n") == number_word(128));

    // Two long keys can have identical length codes. Preserve the
    // renamed field even when the new value borrows an older buffer.
    auto chunk = field_value(before, "retainedBuffer");
    data.replace(t.cursor(number_word(130), chunk, "retainedWindow"), before);
    auto renamed = data.lend(space);
    check(!field_value(renamed, "retainedBuffer"));
    check(field_value(renamed, "retainedWindow"));
    auto slice = space.span(layout, original.substr(1));
    data.replace(t.cursor(number_word(131), slice, "retainedWindow"), renamed);
    auto last = data.lend(space);
    check(contents(*node_of(field_value(last, "retainedWindow"))) == original.substr(1));
    check(field_value(last, "n") == number_word(131));
    data.replace(nothing, last);
    check(data.owned().kind == Kind::unit);
    check(contents(*node_of(held)).size() == 24576 && original.back() == 'x');
}
// A succession of overlapping windows must retain a single owner
// until it is more than twice the size of the remaining window.
void shrink(Layout layout) {
    Scope scope;
    Trial t;
    auto& space = t.space;
    Snapshot data(unit());
    std::string input(512, 'a');
    for (size_t i = 0; i < input.size(); ++i)
        input[i] = char('a' + i % 23);
    auto seed = space.span(layout, input);
    data.replace(t.cursor(number_word(0), seed), data.lend(space));
    auto previous = data.lend(space);
    auto content = [&](Word x) { return contents(*node_of(field_value(x, "retainedBuffer"))); };
    auto first = content(previous);
    check(first == input && first.data() != input.data());
    for (size_t i = 1; i <= 257; ++i) {
        auto buffer = space.span(layout, content(previous).substr(1));
        data.replace(t.cursor(number_word(static_cast<int64_t>(i)), buffer), previous);
        previous = data.lend(space);
        const auto now = content(previous);
        check(now == std::string_view(input).substr(i));
        check((now.data() == first.data() + i) == (i <= 256));
    }
    check(first == input);
    // Taking a shorter prefix after dropping from the front uses
    // both offsets. Transfer the final result through the owned ABI.
    auto sample = content(previous).substr(2, 231);
    data.replace(t.cursor(number_word(258), space.span(layout, sample)), previous);
    const auto& item = data.owned().get<Fields>().at("retainedBuffer");
    check((layout == Layout::bytes ? byte_view(item) : std::string_view(string(item))) == sample);
}

void mixed() {
    Scope scope;
    Trial t;
    auto& space = t.space;
    Snapshot data(unit());
    std::string input(500, 'x');
    auto record = [&](Word bytes, Word label) {
        auto parts = space.take<Field>(2);
        parts[0] = Field("data", bytes);
        parts[1] = Field("label", label);
        return row(space, parts, 2);
    };
    auto payload = [&](Word x) { return contents(*node_of(field_value(x, "data"))); };
    data.replace(record(space.span(Layout::bytes, input), space.span(Layout::text, "before")),
                 data.lend(space));
    auto first = data.lend(space);
    auto original = payload(first);
    auto part = space.span(Layout::bytes, original.substr(10, 310));
    // Reject a bad label after validating a reusable span.
    bool failed = false;
    try {
        data.replace(record(part, form_word(Kind::integer)), first);
    } catch (const std::invalid_argument&) {
        failed = true;
    }
    check(failed && payload(data.lend(space)) == input);
    data.replace(record(part, space.span(Layout::text, "after")), first);
    auto second = data.lend(space);
    check(payload(second).data() == original.data() + 10 && payload(second).size() == 310);
    data.replace(record(field_value(second, "data"), space.span(Layout::text, "third")), second);
    auto third = data.lend(space);
    check(payload(third).data() == original.data() + 10 && payload(third).size() == 310);
    // An equal-length unrelated allocation must replace that window.
    std::string different(310, 'y');
    data.replace(record(space.span(Layout::bytes, different), field_value(third, "label")), third);
    different.front() = 'z';
    const auto& final = data.owned().get<Fields>();
    check(byte_view(final.at("data")) == std::string(310, 'y') && string(final.at("label")) == "third");
    check(payload(first) == input && payload(second) == original.substr(10, 310));
}
} // namespace

int main() try {
    buffers(Layout::bytes);
    buffers(Layout::text);
    shrink(Layout::bytes);
    shrink(Layout::text);
    mixed();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
