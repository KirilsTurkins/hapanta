#include "values/space.hpp"
#include "common/request_checkpoint.hpp"
#include "common/value_restart.hpp"
#include "values/entry.hpp"
#include "values/port.hpp"
#include "core/immediate_call.hpp"
#include "core/immediate.hpp"
#include "array/array.hpp"
#include "values/publication.hpp"
#include <algorithm>
#include <memory>
#include <array>
#include "common/launch_io.hpp"

namespace hap::rt::transient {
using Continuation = P (*)(const P* inputs, P left, P right, unsigned entry);
struct Checkpoint {
    Continuation body;
    Word left, right;
    union {
        Site site;             // tail restart, no body
        const uint8_t* inputs; // committed request
    };
    Word values[CheckpointMask::limit + 1];
};
namespace {
struct Forward {
    P fn;
    Word left, right;
    Site call, performed;
};

// Host calls can enter another generated equation on this thread.
// The child borrows only the unused suffix of the same bounded region.
thread_local Space* top = nullptr;
struct Frame {
    Space* parent = top;
    Space space{};
    // Only the most recent committed request can be resumed. Allocate
    // its storage once, independently of any scratch rewinds.
    Checkpoint checkpoint;
    Frame(P self, bool performed) {
        // A namespace-scope thread_local can be initialized at thread
        // startup. Only workers entering generated code need this buffer.
        thread_local const auto bytes = std::make_unique_for_overwrite<std::byte[]>(Space::capacity);
        space.bytes = bytes.get();
        space.handles = arena.values.position();
        space.start = space.cursor = parent ? parent->cursor : 0;
        space.self = borrow(self);
        space.may_forward = performed;
        space.checkpoint = &checkpoint;
        space.calls_left = 1024;
        space.depth = static_cast<unsigned>(arena.depth);
        top = &space;
    }
    ~Frame() {
        top = parent;
    }
};

// An ordinary suffix can retire its own handles. Copy every restored
// value into its arena, including a borrowed capture or self binding.
P restore(Word x) {
    unsigned visits = RecoveryCost::limit;
    auto value = publish(x, 0, visits);
    if (!value)
        throw std::logic_error("unrecoverable saved value");
    return keep(std::move(*value));
}

P recover(const Checkpoint& point, P self, Word env) {
    const auto plan = point.inputs;
    const unsigned count = plan[CheckpointMask::count] + 1u;
    std::array<P, CheckpointMask::limit + 1> inputs;
    for (unsigned i = 0; i < count; ++i)
        inputs[i] = restore(point.values[i]);
    auto a = point.left ? restore(point.left) : nullptr;
    auto b = point.right ? restore(point.right) : nullptr;
    // Finish all ownership transfers before entering the shared body.
    // The executing rule pins its original environment throughout.
    const auto* environment = reinterpret_cast<const Word*>(env);
    const auto captures = CheckpointMask::captures(plan[CheckpointMask::flags]);
    for (unsigned i = 0; i < captures; ++i) {
        const auto ordinal = CheckpointMask::ordinal(plan, i);
        inputs[count + i] = restore(ordinal ? environment[ordinal - 1] : borrow(self));
    }
    return point.body(inputs.data(), a, b, plan[CheckpointMask::entry]);
}

// Examine the caller's live words before entering the child. No slot in
// that frame can change until the generated caller resumes. A decline
// must leave the entire previous checkpoint intact.
bool ready(Space& space, Word left, Word right, const Word* slots, const uint8_t* inputs) {
    unsigned visits = RecoveryCost::limit - CheckpointMask::captures(inputs[CheckpointMask::flags]);
    if ((left && !recoverable(space, left, visits)) || (right && !recoverable(space, right, visits)))
        return false;
    for (unsigned i = 0; i < inputs[CheckpointMask::count]; ++i)
        if (!recoverable(space, slots[inputs[CheckpointMask::header + i]], visits))
            return false;
    return true;
}
} // namespace

HAP_ENTRY P hp_recur(P fn, P a, P b, Site call, Site performed);
namespace {
bool schedule(P fn, Word a, Word b, Site sites) {
    Arguments args;
    if (!fn || !args.prepare(a, b))
        return false;
    // The restart owns the arguments after the native frame returns.
    // Borrowed handles are already live until the arena is rewound.
    auto left = args.left ? keep(std::move(*args.left)) : args.a;
    auto right = args.right ? keep(std::move(*args.right)) : args.b;
    hp_recur(fn, left, right, sites, sites + std::char_traits<char>::length(sites) + 1);
    return true;
}

} // namespace

Word next_batch(Space& space, Word a, Word b, Site sites) {
    auto fn = handle(space.self);
    unsigned visits = RecoveryCost::limit;
    // At a tail call nothing in the old frame is live except the
    // arguments. Keep a restart point for a decline before the next
    // request. Require a new commit and keep the original call budget.
    // Near exhaustion, let the dispatcher reclaim arena handles as well.
    if (fn && space.checkpoint->body && space.calls_left >= 256 && (!a || recoverable(space, a, visits)) &&
        recoverable(space, b, visits)) {
        auto restart = [&](Word left, Word right) {
            auto& point = *space.checkpoint;
            point.body = nullptr;
            point.left = left;
            point.right = right;
            point.site = sites;
        };
        if (!space.in_suffix(a, space.start) && !space.in_suffix(b, space.start)) {
            space.cursor = space.start;
            restart(a, b);
            return yes;
        }
        if (auto moved = compact_tail(space, a, b, space.start)) {
            restart(moved->left, moved->right);
            return reinterpret_cast<Word>(moved);
        }
    }
    space.scheduled = schedule(fn, a, b, sites);
    return 0;
}

Word complete(Word verb, Word a, Word b, Space& space, Site site) {
    const auto fn = handle(verb);
    if (!fn || !site || !b || !space.calls_left || space.depth >= call_depth_limit)
        return 0;
    Arguments args;
    if (!args.prepare(a, b))
        return 0;
    return borrow(ordinary(fn, args.a, args.b, site, space.depth));
}

namespace {
template <class Run>
Word await(Space* space, const Word* slots, Continuation body, const uint8_t* inputs, Run run) {
    // A performed equation owns a recovery point. Pure calls share
    // scratch with it but can never publish an effect.
    if (!space->may_forward || space->depth != arena.depth)
        return 0;
    const auto flags = inputs[CheckpointMask::flags];
    const auto left = flags & CheckpointMask::left ? slots[2] : 0;
    const auto right = flags & CheckpointMask::right ? slots[3] : 0;
    if (!ready(*space, left, right, slots, inputs))
        return 0;
    auto answer = run();
    if (!answer)
        return 0;

    // Commit without allocating, invoking user code or inspecting a
    // value again. A new success supersedes the last reply atomically
    // from the perspective of the suspended caller.
    auto& point = *space->checkpoint;
    point.body = body;
    point.left = left;
    point.right = right;
    point.inputs = inputs;
    point.values[0] = answer;
    for (unsigned i = 0; i < inputs[CheckpointMask::count]; ++i)
        point.values[i + 1] = slots[inputs[CheckpointMask::header + i]];
    space->saved = true;
    return answer;
}

Word io(Site name, Word input, Site call, Site performed, Space& space) {
    std::string_view value;
    if (std::string_view(name) == launch_io::print && text_span(input, value)) {
        print_text(value, performed);
        return nothing;
    }
    if (std::string_view(name) == launch_io::read_line && scalar(input) == nothing) {
        auto line = read_text(performed);
        // The input was consumed. Even at a full scratch boundary this
        // must return the original line without retrying the request.
        if (line.size() <= Space::span_limit) {
            if (auto part = space.take<char>(std::max<size_t>(1, line.size()))) {
                std::copy(line.begin(), line.end(), part);
                if (auto reply = space.put(Layout::text, part, line.size()))
                    return reply;
            }
        }
        return borrow(keep(text(std::move(line))));
    }
    Arguments args;
    if (!args.prepare(0, input))
        return 0;
    return borrow(hp_io_now(name, args.b, call, performed));
}
} // namespace

HAP_ENTRY Word hp_local_await(Word verb, Word a, Word b, Space* space, Site call, Site performed,
                               const Word* slots, Continuation body, const uint8_t* inputs) {
    auto fn = handle(verb);
    if (!fn)
        return 0;
    return await(space, slots, body, inputs, [&]() -> Word {
        if (auto answer = request(verb, a, b, *space, performed))
            return answer;
        Arguments args;
        if (!args.prepare(a, b))
            return 0;
        return borrow(keep(invoke_now(fn, args.a, args.b, call, performed, ReplyMode::request)));
    });
}

HAP_ENTRY Word hp_local_io(Site name, Word input, Site call, Space* space, Site performed, Word,
                            const Word* slots, Continuation body, const uint8_t* inputs) {
    return await(space, slots, body, inputs, [&] { return io(name, input, call, performed, *space); });
}
HAP_ENTRY Word hp_local_finish_io(Site name, Word input, Site call, Space* space, Site performed) {
    if (!space->may_forward || space->depth != arena.depth)
        return 0;
    return io(name, input, call, performed, *space);
}

Word forward(Space& space, P fn, Word a, Word b, Site call, Site performed) {
    auto work = space.take<Forward>();
    if (!work)
        return 0;
    *work = {fn, a, b, call, performed};
    return space.put(Layout::forward, work, 1);
}

std::optional<Word> execute(Method method, P self, Word env, Word left, Word right, bool performed,
                            Space* caller) {
    Frame frame(self, performed);
    auto& space = frame.space;
    if (caller)
        space.calls_left = caller->calls_left;
    Forward work{};
    Arguments args;
    try {
        auto x = method(env, left, right, &space);
        if (caller)
            caller->calls_left = space.calls_left;
        if (space.scheduled)
            return Word{0};
        if (auto item = object(x, Layout::forward)) {
            const auto& pending = *static_cast<const Forward*>(item->data);
            if (args.prepare(pending.left, pending.right))
                work = pending;
        } else if (x) {
            unsigned visits = RecoveryCost::limit;
            if (caller) {
                // Publication has exactly the same shape and visit
                // limits. A rejected tree cannot become an owned value
                // by traversing and allocating its prefix a second time.
                if (recoverable(space, x, visits)) {
                    x = space.finish(x, caller->cursor);
                    caller->cursor = space.cursor;
                    return x;
                }
            } else if (auto value = publish(x, 0, visits))
                return borrow(keep(std::move(*value)));
        }
    } catch (const std::invalid_argument&) {
        // A pure primitive declined. Resume after the last committed
        // request, or return to the ordinary entry if there was none.
    }
    if (!work.fn) {
        if (!space.saved)
            return {};
        const auto* point = space.checkpoint;
        if (!point->body) {
            if (!schedule(self, point->left, point->right, point->site))
                throw std::logic_error("unrecoverable tail arguments");
            return Word{0};
        }
        return borrow(recover(*point, self, env));
    }
    // All escaping values are already owned by the caller. A terminal
    // forward can immediately release its portion of the region.
    top = frame.parent;
    return borrow(keep(invoke_now(work.fn, args.a, args.b, work.call, work.performed, ReplyMode::request)));
}

std::optional<P> attempt(Method method, P self, Word env, P left, P right, bool performed) {
    const auto mark = arena.values.size();
    if (auto result = execute(method, self, env, borrow(left), borrow(right), performed, nullptr))
        return handle(*result);
    // Only a complete decline permits a fresh ordinary invocation.
    // Saved continuations and scheduled calls still own their inputs.
    arena.values.rewind(mark);
    return {};
}
} // namespace hap::rt::transient
