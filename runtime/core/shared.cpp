#include "core/algorithm.hpp"
#include "core/park.hpp"
#include "core/seal.hpp"
#include "core/shared.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <optional>
#include <unordered_set>

namespace hap::rt {
namespace {
// An old ticket retains only the identity, never an old value or the
// cell. A distinct allocation on every publication prevents ABA even
// when two successful updates store bitwise identical data.
struct Identity {};
struct Ticket final : Opaque {
    std::shared_ptr<const Identity> owner;
    explicit Ticket(std::shared_ptr<const Identity> id) : owner(std::move(id)) {}
};
struct Snapshot {
    const V value;
    mutable std::once_flag observed;
    mutable V view;

    explicit Snapshot(V v) : value(std::move(v)) {}

    // Value-only reads do not need a revision or a wrapper record.
    // Concurrent first observations must still agree on one ticket.
    const V& inspect(const std::shared_ptr<const Identity>& owner) const {
        std::call_once(observed, [&] {
            auto ticket =
                stored(Kind::opaque, Resource(std::make_shared<Ticket>(owner)), {}, revision_form());
            Fields fields;
            fields.emplace("revision", std::move(ticket));
            fields.emplace("value", value);
            view = record(std::move(fields));
        });
        return view;
    }
};
// An explicit form may describe a collection of cells. Derive a
// strictly greater level from the referenced forms, including empty
// vectors. A reference can only point down, independent of write order.
struct CellForm final : Opaque {
    size_t level;
    explicit CellForm(size_t n) : level(n) {}
};
V cell_form(size_t level) {
    auto make = [](size_t n) {
        auto type = stored(Kind::opaque, Resource(std::make_shared<CellForm>(n)));
        type.form = true;
        return type;
    };
    static const V data = make(0);
    if (!level)
        return data;
    static std::mutex guard;
    static Cells levels;
    std::lock_guard lock(guard);
    while (levels.size() < level)
        levels.push_back(make(levels.size() + 1));
    return levels[level - 1];
}
size_t level_of(const V& form) {
    if (!form.payload)
        return 0;
    size_t level = 0;
    std::vector<P> pending{&form};
    std::unordered_set<const Storage*> seen;
    while (!pending.empty()) {
        auto v = pending.back();
        pending.pop_back();
        if (!v->form || !v->payload || !seen.insert(v->payload.get()).second)
            continue;
        if (v->kind == Kind::opaque) {
            if (auto t = dynamic_cast<const CellForm*>(v->get<Resource>().get()))
                level = std::max(level, t->level + 1);
        } else if (auto fields = v->payload->get_if<Fields>()) {
            for (const auto& [_, x] : *fields)
                pending.push_back(&x);
        } else if (auto choices = v->payload->get_if<Cells>()) {
            for (const auto& x : *choices)
                pending.push_back(&x);
        }
    }
    return level;
}

struct Readers {
    std::mutex guard;
    TaskEvent changed;
};
#if defined(__cpp_lib_atomic_shared_ptr) && __cpp_lib_atomic_shared_ptr >= 201711L
using Publication = std::atomic<std::shared_ptr<const Snapshot>>;
#else
// Some libc++ releases implement the shared_ptr atomic operations only
// as free functions. Keep the compare-and-exchange and ordering identical.
class Publication {
    using Pointer = std::shared_ptr<const Snapshot>;
    Pointer value;

  public:
    explicit Publication(Pointer initial) : value(std::move(initial)) {}
    Pointer load(std::memory_order order = std::memory_order_seq_cst) const {
        return std::atomic_load_explicit(&value, order);
    }
    bool compare_exchange_strong(Pointer& expected, Pointer desired) {
        return std::atomic_compare_exchange_strong(&value, &expected, std::move(desired));
    }
};
#endif

struct Shared final : Opaque {
    const size_t level;
    const bool inferred;
    std::once_flag described;
    V pattern;
    const std::shared_ptr<const Identity> owner = std::make_shared<Identity>();
    Publication current;
    // Most cells never park a reader. Allocate a wait queue on demand
    // and keep it until the last handle (including any waiter) is gone.
    std::atomic<Readers*> readers = nullptr;

    Shared(size_t n, V type, V initial)
        : level(n), inferred(!type.form), pattern(std::move(type)),
          current(std::make_shared<const Snapshot>(std::move(initial))) {}
    ~Shared() override {
        delete readers.load(std::memory_order_relaxed);
    }

    Readers& subscribe() {
        auto slot = readers.load();
        if (!slot) {
            auto created = std::make_unique<Readers>();
            if (readers.compare_exchange_strong(slot, created.get()))
                slot = created.release();
        }
        return *slot;
    }

    // Simple initial data proves its own exact form. Defer copying the
    // form tree until a writer actually needs it. Every publication is
    // checked here before exchange, so the first observer sees the seed.
    const V& type_of(const Snapshot& expected) {
        if (inferred)
            std::call_once(described, [&] { pattern = describe_value(expected.value); });
        return pattern;
    }
};

template <class T> T* resource(const V& x) {
    if (x.kind != Kind::opaque || !x.scalar() || x.form)
        return nullptr;
    return dynamic_cast<T*>(x.get<Resource>().get());
}

// The published graph may share immutable buffers and contain sealed
// data. A closure, request or resource could create a cycle
// or smuggle a borrowed port into a longer-lived location. Inspect the
// representation internally without exposing it through the language.
bool plain(const V& v) {
    return !v.form && v.kind >= Kind::integer && v.kind <= Kind::unit;
}
bool simple_data(const V& value) {
    if (plain(value))
        return true;
    if (value.kind != Kind::record || value.form || !value.scalar())
        return false;
    const auto& fields = value.get<Fields>();
    return std::all_of(fields.begin(), fields.end(), [](auto& f) { return plain(f.second); });
}
V plain_cell(const V& initial) {
    auto cell = std::make_shared<Shared>(0, V{}, initial);
    return stored(Kind::opaque, Resource(std::move(cell)), {}, cell_form(0));
}
bool shareable(const V& root, size_t level) {
    if (simple_data(root))
        return true;
    std::vector<P> pending{&root};
    std::unordered_set<const Storage*> seen;
    while (!pending.empty()) {
        auto item = pending.back();
        pending.pop_back();
        if (plain(*item))
            continue;
        if (item->form || !item->payload || item->kind == Kind::verb || item->kind == Kind::request ||
            item->kind == Kind::view || item->kind == Kind::range || item->kind == Kind::any)
            return false;
        if (!seen.insert(item->payload.get()).second)
            continue;
        const auto& data = *item->payload;
        if (item->kind == Kind::opaque && item->scalar()) {
            if (auto content = sealed_data(*item))
                pending.push_back(content);
            else if (auto cell = resource<Shared>(*item)) {
                if (cell->level >= level)
                    return false;
            } else if (!resource<Ticket>(*item))
                return false;
        } else if (auto list = data.get_if<Cells>()) {
            for (const auto& x : *list)
                if (!plain(x))
                    pending.push_back(&x);
        } else {
            auto fields = data.get_if<Fields>();
            if (auto columns = data.get_if<Columns>())
                fields = &columns->values;
            if (!fields)
                return false;
            for (const auto& [_, x] : *fields)
                if (!plain(x))
                    pending.push_back(&x);
        }
    }
    return true;
}

V create(P pattern, const V& initial) {
    if (!pattern && simple_data(initial))
        return plain_cell(initial);
    const auto level = pattern ? level_of(*pattern) : 0;
    if (!pattern && initial.kind == Kind::any)
        throw std::invalid_argument("⍞ needs an element form for an empty initial array");
    V type = pattern ? *pattern : describe_value(initial);
    auto value = form_candidate(&initial, &type);
    check_form(value, type);
    if (!shareable(value, level))
        throw std::invalid_argument("⍞ requires immutable data or explicitly typed lower-level cells");
    auto cell = std::make_shared<Shared>(level, std::move(type), std::move(value));
    return stored(Kind::opaque, Resource(std::move(cell)), {}, cell_form(level));
}
V exchange(Shared& ref, const V& edit) {
    if (edit.kind != Kind::record || !edit.scalar() || edit.form || edit.get<Fields>().size() != 2 ||
        !has(edit, "revision") || !has(edit, "value"))
        throw std::invalid_argument("⍞ expects ⟨⟩, ⟨after⟩ or ⟨revision, value⟩");
    const auto& fields = edit.get<Fields>();
    const auto& revision = fields.at("revision");
    auto token = resource<Ticket>(revision);
    if (!token || token->owner != ref.owner)
        return tag("rejected", unit());
    auto expected = ref.current.load(std::memory_order_acquire);
    if (expected->inspect(ref.owner).get<Fields>().at("revision").payload != revision.payload)
        return tag("conflict", unit());
    V value;
    try {
        const auto& type = ref.type_of(*expected);
        value = form_candidate(&fields.at("value"), &type);
        Constraints constraints;
        if (!shareable(value, ref.level) || !conforms(value, type, constraints))
            return tag("rejected", unit());
    } catch (const std::invalid_argument&) {
        return tag("rejected", unit());
    }
    auto next = std::make_shared<const Snapshot>(std::move(value));
    auto answer = tag("committed", next->inspect(ref.owner));
    // The entire payload and its revision have a single publication
    // point. No user code or shape checks execute in the atomic region.
    // Publication, reader registration and the predicate recheck are
    // sequentially consistent. Either the writer sees the wait queue,
    // or the first subscriber sees the new version before it sleeps.
    if (!ref.current.compare_exchange_strong(expected, next))
        return tag("conflict", unit());
    if (auto slot = ref.readers.load()) {
        std::lock_guard lock(slot->guard);
        slot->changed.notify_all();
    }
    return answer;
}
V after(Shared& ref, const V& revision) {
    auto token = resource<Ticket>(revision);
    if (!token || token->owner != ref.owner)
        return tag("rejected", unit());
    if (poll_tasks)
        poll_tasks();
    auto seen = ref.current.load(std::memory_order_acquire);
    if (seen->inspect(ref.owner).get<Fields>().at("revision").payload == revision.payload) {
        auto& queue = ref.subscribe();
        std::unique_lock lock(queue.guard);
        queue.changed.wait(lock, [&] { return ref.current.load() != seen; });
        seen = ref.current.load(std::memory_order_acquire);
    }
    return tag("changed", seen->inspect(ref.owner));
}
V access(P left, const V& right) {
    check_effect();
    if (!left || left->form)
        return create(left, right);
    auto ref = resource<Shared>(*left);
    if (!ref)
        throw std::invalid_argument("⍞ requires a shared cell or an initial form");
    if (right.kind == Kind::record && right.scalar() && right.get<Fields>().size() == 1) {
        const auto& item = *right.get<Fields>().begin();
        if (item.first == "after")
            return after(*ref, item.second);
    }
    if (right.kind != Kind::unit || !right.scalar())
        return exchange(*ref, right);
    auto snapshot = ref->current.load(std::memory_order_acquire);
    return snapshot->inspect(ref->owner);
}

void concrete(const V& right) {
    if (right.form)
        throw std::invalid_argument("⍞ requires a concrete right argument");
}
} // namespace

bool publication_data(const V& value) {
    return shareable(value, 0);
}

// A proven tail builder appends independent plain cells over a vector,
// optionally selecting one named field from each row. No reference can
// escape before the builder returns. Unsupported rows replay the original
// loop to preserve the first failing subscript, field or publication.
HAP_ENTRY P hp_cell_vector(P prefix, P rows, P self, Site field_name) {
    if (write_scope || prefix->form || prefix->shape.size() != 1 || named(prefix->shape) ||
        prefix->kind != Kind::opaque || element_form(*prefix).payload != cell_form(0).payload || rows->form ||
        rows->shape.size() != 1 || rows->size() < prefix->size())
        return nullptr;
    const auto& impl = *self->get<Closure>();
    if (impl.operation || impl.rules.size() != 1)
        return nullptr;
    const auto& r = impl.rules.front();
    if (!r.effect || !r.dyad || r.returns.form || r.left.kind != Kind::any || r.right.kind != Kind::any ||
        r.left.form || r.right.form || r.lcell || r.rcell || r.lform || r.rform)
        return nullptr;
    const V* source = rows;
    auto field = std::string_view(field_name);
    if (!field.empty() && rows->payload->get_if<Columns>()) {
        const auto& columns = rows->get<Columns>().values;
        auto at = columns.find(field);
        if (at == columns.end())
            return nullptr;
        source = &at->second;
        field = {};
    }
    const auto n = rows->size();
    if (source->form || source->shape.size() != 1 || source->size() != n)
        return nullptr;
    Cells out = prefix->get<Cells>();
    out.reserve(n);
    for (size_t i = out.size(); i < n; ++i) {
        auto row = cell(*source, i);
        P item = &row;
        if (!field.empty()) {
            if (row.kind != Kind::record || row.form || !row.scalar())
                return nullptr;
            const auto& fields = row.get<Fields>();
            auto it = fields.find(field);
            if (it == fields.end())
                return nullptr;
            item = &it->second;
        }
        if (!simple_data(*item))
            return nullptr;
        out.push_back(plain_cell(*item));
        if (poll_tasks)
            poll_tasks();
    }
    return keep(stored(Kind::opaque, std::move(out), vector_shape(n), cell_form(0)));
}

HAP_ENTRY P hp_shared_value(P a, P b, Site construction, Site performance, Site projection) {
    at(construction, [&] { concrete(*b); });
    if (b->kind == Kind::unit && b->scalar()) {
        if (auto ref = resource<Shared>(*a)) {
            check_effect();
            return keep(ref->current.load(std::memory_order_acquire)->value);
        }
    }
    auto answer = at(performance, [&] { return access(a, *b); });
    return result(projection, [&] { return field(answer, "value"); });
}

HAP_ENTRY P hp_shared(P a, P b, P, Site site) {
    return result(site, [&] {
        concrete(*b);
        auto task = std::make_shared<Callable>();
        task->operation = [left = a ? std::optional{*a} : std::nullopt, right = *b](P, P, Site s) {
            return at(s, [&] { return access(left ? &*left : nullptr, right); });
        };
        return stored(Kind::request, std::move(task));
    });
}
HAP_ENTRY P hp_shared_now(P a, P b, Site construction, Site performance) {
    at(construction, [&] { concrete(*b); });
    return result(performance, [&] { return access(a, *b); });
}
} // namespace hap::rt
