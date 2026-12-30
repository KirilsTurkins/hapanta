#include "core/slice.hpp"
#include "common/integer_slot.hpp"
#include "standard/desktop/desktop.hpp"
#include "standard/web/server.hpp"

#include <array>
#include <iostream>
#include <limits>
#include <thread>
#include <type_traits>

namespace hap::rt {
extern "C" P hp_number(uint64_t bits, const char* number, const char* type, Site site);
extern "C" P hp_retire(P result, V* a, V* b, V* c) noexcept;
} // namespace hap::rt

namespace hap::rt::lib {
extern "C" P hp_std_fixture_Window(P, P, P, Site);
}

namespace {
using namespace hap::rt;
using namespace hap::rt::lib;
void check(bool valid, const char* message) {
    if (!valid)
        throw std::runtime_error(message);
}

static_assert(sizeof(Integer) <= 3 * sizeof(uint64_t));
static_assert(std::is_nothrow_move_constructible_v<Exact>);
static_assert(sizeof(V) <= sizeof(hap::Shape) + sizeof(std::shared_ptr<Storage>) + sizeof(void*));

void handle_pages() {
    std::weak_ptr<Storage> returned;
    {
        HandleStack stack;
        auto head = &stack.emplace_back(text("caller"));
        const size_t count = 4097;
        for (auto i = 0u; i < count; ++i)
            stack.emplace_back(stack.integer(i));
        auto retained = stack.back();
        check(index(retained) == count - 1, "wrong final handle");
        const auto boundary = stack.size();
        auto nested = &stack.emplace_back(text("nested"));
        auto owner = std::weak_ptr(nested->payload);
        for (auto i = 0u; i < count; ++i)
            stack.emplace_back(stack.integer(i));
        check(string(*head) == "caller" && string(*nested) == "nested", "handle moved as pages grew");
        stack.rewind(boundary);
        check(owner.expired() && stack.size() == boundary, "partial rewind left live handles");
        stack.rewind(1);
        for (size_t size : {127, 128, 129, 256, 257}) {
            for (size_t i = 0; i < size; ++i)
                stack.emplace_back(stack.integer(-1));
            check(&stack.back() != head && index(retained) == count - 1, "reused a shared integer");
            stack.rewind(1);
            check(&stack.back() == head, "caller handle moved on rewind");
        }
        // Cross the page directory's idle limit, then reuse the stack.
        for (size_t i = 0; i < 131073; ++i)
            stack.emplace_back(V(retained));
        stack.rewind(0);
        check(stack.size() == 0 && retained.payload.use_count() == 1, "deep rewind retained handles");
        head = &stack.emplace_back(text("new call"));
        check(string(*head) == "new call", "stack unusable after deep rewind");
        // Thread shutdown can also destroy a stack with live entries.
        returned = head->payload;
    }
    check(returned.expired(), "stack destruction leaked a live handle");
}

void fixed_literals() {
    std::array<P, 8> addresses{};
    {
        std::array<std::jthread, 8> workers;
        for (size_t i = 0; i < workers.size(); ++i)
            workers[i] = std::jthread([&, i] { addresses[i] = hp_number(9, nullptr, "i64", "memory"); });
    }
    for (auto address : addresses)
        check(address == hp_number(9, nullptr, "i64", "memory"), "literal depended on worker lifetime");
    for (int64_t n : {-17, -16, -1, 0, 15, 16}) {
        Scope scope;
        auto x = hp_number(uint32_t(n), nullptr, "i32", "memory");
        auto y = hp_number(uint64_t(n), nullptr, "i64", "memory");
        check(x->kind == Kind::i32 && y->kind == Kind::i64 && x->get<Ints>().front() == n &&
                  y->get<std::vector<int64_t>>().front() == n,
              "fixed-width literal changed type or sign");
        if (n >= -16 && n < 16) {
            auto copy = *y;
            check(arena.values.size() == scope.mark && !copy.writable(), "literal lost its permanent owner");
        } else
            check(arena.values.size() == scope.mark + 2, "large literals entered the small constant table");
    }
}

void exact_digits() {
    const auto bottom = Integer::natural(UINT64_MAX);
    const auto edge = bottom + 1;
    check(edge.str() == "18446744073709551616" && edge.bits() == 65, "carry out of inline magnitude");
    check(edge - bottom == Integer(1) && bottom - edge == Integer(-1), "borrow into inline magnitude");
    const auto prefix = Integer::parse("0x1" + std::string(32790, '0'));
    check((prefix + edge) - prefix == edge, "near cancellation lost the remaining high digit");
    auto large = -(edge * edge + 7);
    auto copy = large;
    auto moved = std::move(large);
    check(copy == moved && copy.hash() == moved.hash(), "wide copy lost digits");
    large = Integer(std::numeric_limits<int64_t>::min());
    copy = bottom;
    check(large.signed64() == INT64_MIN && copy == bottom, "reassigned wide storage");
    auto [quotient, remainder] = divide(moved, edge);
    check(quotient == -edge && remainder == Integer(-7), "wide signed division");
    check(!(-Integer(0)).neg() && (-bottom + bottom).zero(), "negative zero");
    Integer bytes;
    for (size_t size : {7, 8, 9, 12, 16, 17, 127, 4096}) {
        auto expected = Integer::parse("0x" + std::string(size * 2, 'f'));
        check(Integer::decode_bytes(std::string(size, '\xff'), 256, 0, bytes) && bytes == expected,
              "base-256 digit growth");
        check(!Integer::decode_bytes("111112", 2, '0', bytes) && bytes == expected,
              "failed decode changed output");
    }
}

void compact_ranges() {
    // At the signed endpoint only touch a small tail. A native span
    // must not expand the eight GiB logical parent.
    constexpr uint32_t n = uint32_t(INT32_MAX) + 1;
    V parent{Kind::i32, vector_shape(n), false, Storage::indices_i32(n)};
    auto owner = std::weak_ptr(parent.payload);
    auto large = borrow_slice(parent, 5, n);
    auto tail = borrow_slice(large, n - 10, n - 5);
    parent = large = {};
    check(owner.expired() && tail.size() == 5, "a tiny progression retained its parent");
    check(slice_item(tail, 4).get<Ints>().front() == INT32_MAX &&
              elements<int32_t>(tail).front() == INT32_MAX - 4,
          "nested progression range");
    try {
        slice_item(tail, 5);
        throw std::runtime_error("out-of-range slice item accepted");
    } catch (const std::out_of_range&) {
    }
    for (auto last : {219, 60000}) {
        std::vector<uint32_t> input(8192, 1);
        input.back() = uint32_t(last);
        V column{Kind::i32, vector_shape(input.size()), false, Storage::compact_i32<uint32_t>(input)};
        auto part = borrow_slice(column, 8190, 8192);
        auto width = last > 255 ? 2u : 1u;
        auto raw = static_cast<const uint8_t*>(column.payload->compact_data(width));
        auto* window = borrowed(part);
        check(raw && window && window->owner != column.payload && !window->first &&
                  window->owner->compact_data(width) == raw + 8190 * width,
              "small slice copied narrow data or kept the parent view");
        check(slice_item(part, 1).get<Ints>().front() == last &&
                  materialize(part).get<Ints>() == Ints{1, last},
              "compact range copy");
        auto* window_data = elements<int32_t>(part).data();
        check(input_data(part) == window_data && window_data[1] == last, "unstable native slice");
        auto* address = column.get<Ints>().data();
        check(window_data != address + 8190, "native slice widened its parent");
        auto twin = V{Kind::i32, column.shape, false, std::make_shared<Storage>(*column.payload)};
        twin.write<Ints>()[0] = 9;
        check(column.get<Ints>().front() == 1, "writer moved a shared view");
        auto& writable = column.write<Ints>();
        check(writable.data() == address && writable.back() == last, "last writer copied the view");
        writable.back() = -2;
        column = {};
        check(window_data[1] == last && materialize(part).get<Ints>().back() == last,
              "borrowed column changed after a private write");
    }
}

void retirement() {
    auto dead = stored(Kind::i32, Ints{1}, {{std::string(512, 'x'), 1, {}}});
    auto live = dead;
    check(hp_retire(&live, &dead, &live, nullptr) == &live, "retired result");
    check(dead.shape.capacity() == 0 && !dead.payload && live.shape.front().name.size() == 512 &&
              live.get<Ints>().front() == 1,
          "retirement lost a live alias or held a shape");
    check(hp_retire(&IntegerSlot::word32, nullptr, nullptr, nullptr) == &IntegerSlot::word32,
          "retired scalar marker");
}

void prototypes() {
    auto type = form(Kind::record);
    type.payload = record({{"key", form(Kind::text)}}).payload;
    auto owner = std::weak_ptr(type.payload);
    auto original = stored(Kind::record, Cells{}, vector_shape(0), type);
    auto copy = std::make_shared<Storage>(*original.payload);
    original.payload->set_element(form(Kind::alternative));
    type = {};
    check(!owner.expired() && copy->element().kind == Kind::record, "lost copied element form");
    copy.reset();
    check(owner.expired(), "replaced element form stayed alive");
}

// A trace detail can contain a delayed operation on the very fixture
// being observed. Dropping the report must release both sides of the
// cycle, even if emitting the final release event exceeds the budget.
void fixture_lifetime(bool limited) {
    std::weak_ptr<Journal> observed;
    V report;
    try {
        Fixture scope(record({{"traceLimit", integer(limited ? 2 : 3)}}));
        observed = scope.log;
        auto operation = scope.verb([owner = scope.log](P, P, Site) {
            owner->add("called");
            return unit();
        });
        scope.log->add("self", apply(operation, unit(), "memory"));
        report = scope.observed(unit());
        check(!limited, "missed fixture budget failure");
    } catch (const std::invalid_argument& error) {
        if (!limited || std::string_view(error.what()) != "test trace budget exceeded")
            throw;
    }
    if (!limited) {
        auto trace = field(field(report, "observed"), "trace");
        check(trace.size() == 3 && string(field(cell(trace, 2), "event")) == "release",
              "trace changed when released");
        try {
            perform(field(cell(trace, 1), "detail"), "memory");
            throw std::runtime_error("saved request escaped fixture");
        } catch (const std::invalid_argument& error) {
            check(std::string_view(error.what()) == "borrowed capability used outside its scope",
                  "saved request failed for the wrong reason");
        }
        report = {};
    }
    check(observed.expired(), limited ? "failed fixture kept its log" : "fixture kept its own trace");
}

V program_with(V initial) {
    auto views = callable([](P, P, Site) { return byte_vector({}); });
    return record({{"initial", std::move(initial)},
                   {"serial", flag(false)},
                   {"icon", byte_vector({})},
                   {"views", views}});
}

void escaped_window_request() {
    V report;
    std::weak_ptr<Storage> model;
    {
        Scope frame;
        auto seed = text(std::string(65536, 'x'));
        model = seed.payload;
        auto save = callable([](P, P ports, Site site) {
            return record({{"pending", apply(field(*ports, "send"), unit(), site)}});
        });
        auto spec = record({{"config", unit()}, {"program", program_with(std::move(seed))}, {"run", save}});
        report = perform(*hp_std_fixture_Window(nullptr, &spec, nullptr, "memory"), "memory");
    }
    check(model.expired(), "expired window request retained the initial model");
    auto pending = field(field(field(report, "observed"), "reply"), "pending");
    try {
        perform(pending, "memory");
        throw std::runtime_error("escaped window request was usable");
    } catch (const std::invalid_argument& error) {
        check(std::string_view(error.what()) == "borrowed capability used outside its scope",
              "wrong failure for an expired window");
    }
}

// An escaped fixture client is still a valid value. Its expired lease
// must prevent use without keeping the application's data alive.
void escaped_service_request() {
    struct Service final : http::Application {
        std::string body = std::string(65536, 'q');
        http::Response dispatch(http::Delivery&, Site) override {
            http::Response result;
            result.status = 200;
            result.body = body;
            return result;
        }
    };
    V report;
    std::weak_ptr<Service> observed;
    {
        Fixture scope(record({{"traceLimit", integer(8)}}));
        auto app = std::make_shared<Service>();
        observed = app;
        auto port = std::make_shared<http::Local>(app, scope);
        http::Message message;
        message.method = "GET";
        message.path = "/";
        auto reply = port->visit(std::move(message), "memory");
        check(reply.status == 200 && reply.body == app->body, "live fixture lost its service");
        auto client = http::client(port, false);
        report = scope.observed(apply(field(client, "send"), unit(), "memory"));
    }
    check(observed.expired(), "expired client retained its service");
    try {
        perform(field(field(report, "observed"), "reply"), "memory");
        throw std::runtime_error("escaped service request was usable");
    } catch (const std::invalid_argument& error) {
        check(std::string_view(error.what()) == "borrowed capability used outside its scope",
              "wrong failure for an expired service");
    }
}

void desktop_jobs() {
    auto program = program_with(unit());
    ui::Machine host(program, "memory");
    auto work = callable([](P, P, Site) { return unit(); }, true);
    auto done = callable([](P, P, Site) -> V { throw std::runtime_error("closed window got a reply"); });
    auto launch = [&](std::string key) {
        host.launch(
            "closed",
            record({{"key", text(std::move(key))}, {"work", apply(work, unit(), "memory")}, {"done", done}}));
    };
    for (size_t i = 0; i < 128; ++i) {
        launch(std::to_string(i));
        host.jobs.front()->worker.join();
        check(host.terminal() && host.jobs.empty(), "finished job retained");
    }
    check(host.trace_generation.empty(), "live host accumulated completed keys");
    launch("same");
    try {
        launch("same");
        throw std::runtime_error("duplicate active work accepted");
    } catch (const std::invalid_argument&) {
    }
    host.cancel("same");
    launch("same");
    check(host.jobs.front()->retired && !host.jobs.back()->retired, "replacement lost job ordering");
    host.shutdown();
    check(host.jobs.empty(), "shutdown retained jobs");
}
} // namespace

int main() try {
    handle_pages();
    fixed_literals();
    exact_digits();
    compact_ranges();
    retirement();
    prototypes();
    fixture_lifetime(false);
    fixture_lifetime(true);
    escaped_window_request();
    escaped_service_request();
    desktop_jobs();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
