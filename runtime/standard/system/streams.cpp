#include "standard/system/streams.hpp"
#include "values/port.hpp"
#include <algorithm>
#include <cstring>

namespace hap::rt::lib {
namespace {
struct Cursor {
    std::mutex guard;
    size_t position = 0;
    V terminal;
    NextItem next;

    SourceEvent read(Site site) {
        context.poll();
        std::unique_lock lock(guard, std::try_to_lock);
        require(lock.owns_lock(), "source already has a consumer");
        if (terminal.kind != Kind::any)
            return terminal;
        auto event = next(site);
        auto value = std::get_if<V>(&event);
        if (!value || has(*value, "item"))
            ++position;
        else {
            if (has(*value, "readFailed"))
                *value = read_error(position, string(field(field(*value, "readFailed"), "reason")));
            else
                require(has(*value, "end"), "invalid source event");
            terminal = *value;
        }
        return event;
    }
};

// The same writer may receive both delayed and immediate calls. Keep
// its state and its lease together, even when the callable is mutable.
struct Output {
    std::shared_ptr<Lease> lifetime;
    Writer write;
};

// The operation has committed by the time its reply reaches this
// boundary. A scratch limit must leave the exact reply available for
// publication, without issuing another read or write.
V owned(SourceEvent&& event) {
    if (auto item = std::get_if<std::string>(&event))
        return tag("item", bytes(*item));
    return std::get<V>(std::move(event));
}
V owned(WriteReply&& event) {
    if (auto n = std::get_if<size_t>(&event))
        return tag("written", natural(*n));
    return std::get<V>(std::move(event));
}
transient::Word compact(std::string_view item, transient::Space& space) {
    using namespace transient;
    if (item.size() > Space::span_limit)
        return 0;
    // The provider may immediately reuse its buffer. A view returned by
    // this operation must remain valid across subsequent reads.
    auto data = space.take<char>(std::max<size_t>(1, item.size()));
    if (!data)
        return 0;
    if (!item.empty())
        std::memcpy(data, item.data(), item.size());
    return tag_value(space, "item", space.put(Layout::bytes, data, item.size()));
}
transient::Word compact(size_t n, transient::Space& space) {
    using namespace transient;
    return n <= INT64_MAX ? tag_value(space, "written", number_word(static_cast<int64_t>(n))) : 0;
}
template <class Event> transient::Word deliver(Event event, transient::Space& space) {
    using namespace transient;
    if (event.index() == 1) {
        const auto mark = space.cursor;
        if (auto word = compact(std::get<1>(event), space))
            return word;
        space.cursor = mark;
    }
    return borrow(keep(owned(std::move(event))));
}
} // namespace
V source(const Borrow& scope, NextItem fn) {
    using namespace transient;
    auto state = std::make_shared<Cursor>();
    state->next = std::move(fn);
    auto next = port(
        [state, lifetime = scope.life](P, P x, Site site) {
            lifetime->check();
            require(x && x->kind == Kind::unit, "Next requires unit");
            return owned(state->read(site));
        },
        [state, lifetime = scope.life](Word x, Space& space, Site site) -> Word {
            if (scalar(x) != nothing)
                return 0;
            lifetime->check();
            return deliver(state->read(site), space);
        });
    return tag("next", std::move(next));
}

V sink(const Borrow& scope, Writer write, Pull flush) {
    using namespace transient;
    auto output = std::make_shared<Output>(scope.life, std::move(write));
    auto send = port(
        [output](P, P x, Site site) {
            output->lifetime->check();
            return owned(output->write(octet_view(*x), site));
        },
        [output](Word x, Space& space, Site site) -> Word {
            std::string_view view;
            if (!byte_span(x, view))
                return 0;
            output->lifetime->check();
            return deliver(output->write(view, site), space);
        });
    return record({{"write", std::move(send)},
                   {"flush", scope.verb([fn = std::move(flush)](P, P, Site s) { return fn(s); })}});
}
V read_error(size_t pos, std::string why) {
    return tag("readFailed", record({{"position", natural(pos)}, {"reason", text(std::move(why))}}));
}
V write_error(size_t accepted, std::string why) {
    return tag("writeFailed", record({{"accepted", natural(accepted)}, {"reason", text(std::move(why))}}));
}
V pull(const V& input, Site site) {
    context.poll();
    auto event = run(field(input, "next"), unit(), site);
    require(has(event, "item") || has(event, "end") || has(event, "readFailed"), "invalid source reply");
    return event;
}
V write_to(const V& output, std::string_view data, Site site) {
    context.poll();
    auto r = run(field(output, "write"), bytes(data), site);
    if (has(r, "written"))
        require(count(field(r, "written")) == data.size(), "writer reported partial success");
    else if (has(r, "writeFailed"))
        require(count(field(field(r, "writeFailed"), "accepted")) <= data.size(),
                "writer confirmed too many bytes");
    else
        require(has(r, "uncertain") && count(field(r, "uncertain")) <= data.size(), "invalid writer reply");
    return r;
}
} // namespace hap::rt::lib
