#pragma once

#include <hapanta/detail/calling.h>
#include "common/handle.hpp"
#include "core/exact.hpp"
#include "core/objects.hpp"

#include <cstdint>
#include <cassert>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <variant>

// Application code and the runtime share the host C ABI. In particular,
// a fault must unwind through both generated frames and C++ helpers.
// HAPANTA_CALL is reserved for the separate, nonthrowing kernel ABI.
#define HAP_ENTRY extern "C"

namespace hap::rt {
using Site = const char*;
struct Fault : std::runtime_error {
    using std::runtime_error::runtime_error;
};
[[noreturn]] void fault(Site site, const std::string& message, size_t index = unknown);
template <class F> auto at(Site site, F&& f) {
    try {
        return f();
    } catch (const Fault&) {
        throw;
    } catch (const std::exception& e) {
        fault(site, e.what());
    }
}

const char* spelling(Kind);
Kind kind_of(std::string_view type);
inline bool floating(Kind k) {
    return k == Kind::f32 || k == Kind::f64;
}
inline bool exact(Kind k) {
    return k == Kind::integer || k == Kind::rational;
}
inline bool fixed(Kind k) {
    return k >= Kind::i8 && k <= Kind::u64;
}

struct Callable;
struct Opaque {
    virtual ~Opaque() = default;
};

using Cells = std::vector<V>;
// A named environment remains a single record. Indexed closures pass
// a pointer to the first handle and keep the backing owner in the rule.
inline P environment(P value) {
    return value && value->kind == Kind::any && value->payload ? value->get<Cells>().data() : value;
}
using Fields =
    std::map<std::string, V, std::less<>, detail::ObjectAllocator<std::pair<const std::string, V>>>;
struct Columns {
    Fields values;
};
using Strings = std::vector<std::string>;
using Characters = std::vector<uint32_t>;
using Numbers = std::vector<Exact>;
using Ints = std::vector<int32_t>;
using Bytes = std::vector<uint8_t>;
using Flags = Bytes;
using Singles = std::vector<float>;
using Doubles = std::vector<double>;
// A verified closed monad can publish its argument layout on the
// handle. A fresh equation set must opt in explicitly, so an overload
// or a specialized copy cannot inherit an obsolete entry.
struct Closure {
    std::shared_ptr<Callable> target;
    Site columns = nullptr;
    Closure(std::shared_ptr<Callable> body, Site entry = nullptr) : target(std::move(body)), columns(entry) {}
    Callable& operator*() const noexcept {
        return *target;
    }
    Callable* operator->() const noexcept {
        return target.get();
    }
    explicit operator bool() const noexcept {
        return bool(target);
    }
};
static_assert(sizeof(Closure) <= sizeof(Cells));
using Resource = std::shared_ptr<Opaque>;

struct BufferSlice {
    std::shared_ptr<Storage> owner;
    size_t first;
};
// A nonempty, fully validated arithmetic progression. All its terms
// fit in signed dwords. Index arithmetic uses 64 bits, even when the
// difference of the endpoints would overflow one dword.
struct Progression {
    int32_t first, step;
    uint32_t count;
    int32_t at(uint32_t i) const {
        assert(i < count);
        return int32_t(int64_t(first) + int64_t(step) * i);
    }
};
struct Storage {
  private:
    struct Compact;
    using Frozen = std::shared_ptr<const Compact>;
    // A refinement belongs to the allocation. Every mutable access
    // invalidates it, including writes through a visitor and reuse of
    // an existing destination. No consumer may publish its own bound.
    uint32_t upper = UINT32_MAX;
    // Invalidate borrowed native field layouts before giving out any
    // mutable reference to a record. Saturation disables reuse.
    uint32_t field_revision = 0;
    using Data =
        std::variant<Cells, Fields, Columns, BufferSlice, Strings, Numbers, Ints, Bytes, Singles, Doubles,
                     Closure, Resource, std::vector<int8_t>, std::vector<int16_t>, std::vector<int64_t>,
                     std::vector<uint16_t>, std::vector<uint32_t>, std::vector<uint64_t>, Frozen>;
    Data data;
    // Dense scalars and numeric buffers have no prototype. Keep the
    // immutable descriptor only for values with a richer element form.
    std::shared_ptr<const V> prototype;
    static const Data& expanded(const Compact&);
    static Ints thaw(const Compact&, size_t first = 0, size_t count = std::dynamic_extent);
    static Ints detach(const Frozen&);
    int32_t compact_at(size_t i) const;
    static std::shared_ptr<Storage> freeze(Progression line);

  public:
    const BufferSlice* slice() const noexcept {
        return std::get_if<BufferSlice>(&data);
    }
    // Ordinary readers get the declared width. A proven consumer can
    // instead borrow the original representation at its physical width.
    const auto& contents() const {
        if (const auto* column = std::get_if<Frozen>(&data))
            return expanded(**column);
        return data;
    }
    // Only the logical i32 payload can require expansion. Asking about
    // any other alternative, including a callable or record, is a direct
    // type test and cannot allocate or wait for another reader.
    template <class T> const T* get_if() const noexcept(!std::is_same_v<T, Ints>) {
        if constexpr (std::is_same_v<T, Ints>)
            return std::get_if<T>(&contents());
        else
            return std::get_if<T>(&data);
    }
    auto& edit() {
        if (const auto* column = std::get_if<Frozen>(&data))
            data = detach(*column);
        upper = UINT32_MAX;
        if (std::holds_alternative<Fields>(data) && field_revision != UINT32_MAX)
            ++field_revision;
        return data;
    }
    const void* compact_data(unsigned bytes) const noexcept;
    const Progression* progression() const noexcept;
    int32_t i32_at(size_t i) const {
        if (const auto* cells = std::get_if<Ints>(&data))
            return cells->at(i);
        return compact_at(i);
    }
    Ints copy_i32(size_t first, size_t count) const;
    std::shared_ptr<Storage> window_i32(size_t first, size_t count) const;
    static std::shared_ptr<Storage> indices_i32(uint32_t count);
    static constexpr size_t progression_min = 64;
    static constexpr size_t compact_min = 4096;
    template <class U> static std::shared_ptr<Storage> compact_i32(std::span<const U> input);
    uint32_t record_revision() const noexcept {
        return field_revision;
    }
    uint32_t i32_upper() const noexcept {
        return upper;
    }
    template <class U> bool narrow_i32(std::span<const U> input);
    bool has_element() const noexcept {
        return bool(prototype);
    }
    const V& element() const noexcept {
        static const V empty;
        return prototype ? *prototype : empty;
    }
    void set_element(V value) {
        prototype = std::allocate_shared<V>(detail::ObjectAllocator<V>{}, std::move(value));
    }
    template <class T> Storage(T x, V proto = {}) : data(std::move(x)) {
        if (proto.kind != Kind::any || proto.form || !proto.scalar() || proto.payload)
            set_element(std::move(proto));
    }
};
inline bool V::writable() const {
    return !form && payload && payload.use_count() == 1 && !payload->slice();
}
template <class T> const T& V::get() const {
    if (payload)
        if (auto* value = payload->get_if<T>())
            return *value;
    throw std::invalid_argument("unexpected representation of " + std::string(spelling(kind)));
}
template <class T> T& V::write() {
    if (!payload || payload.use_count() != 1)
        throw std::logic_error("attempted write to shared storage");
    return std::get<T>(payload->edit());
}
template <class T> V stored(Kind k, T data, Shape axes = {}, V proto = {}) {
    auto storage =
        std::allocate_shared<Storage>(detail::ObjectAllocator<Storage>{}, std::move(data), std::move(proto));
    return {k, std::move(axes), false, std::move(storage)};
}
inline Shape vector_shape(size_t n) {
    return {{"", n, {}}};
}
inline V form(Kind kind, Shape shape = {}) {
    return {kind, std::move(shape), true, {}};
}
// A scalar flag is immutable. The extra live owner prevents a copied
// handle from entering an in-place vector kernel as a writable buffer.
inline const V& flag_literal(bool value) {
    static const V flags[]{stored(Kind::flag, Flags{0}), stored(Kind::flag, Flags{1})};
    return flags[value];
}
inline V flag(bool value) {
    return flag_literal(value);
}
V integer(int64_t n);
inline V natural(size_t n) {
    if (n <= INT64_MAX)
        return integer(static_cast<int64_t>(n));
    return stored(Kind::integer, Numbers{Exact(Integer::natural(n))});
}
inline V text(std::string s) {
    // An initializer_list owns const elements and would copy the entire
    // string again when the vector is constructed.
    Strings items;
    items.emplace_back(std::move(s));
    return stored(Kind::text, std::move(items));
}
inline V unit() {
    return {Kind::unit, {}, {}, {}};
}
inline V record(Fields fields) {
    if (fields.empty())
        return unit();
    return stored(Kind::record, std::move(fields));
}
inline V tag(std::string name, V value) {
    Fields fields;
    fields.emplace(std::move(name), std::move(value));
    return record(std::move(fields));
}
V byte_vector(std::string_view input);
// The view borrows the backing array. Never take it from a temporary handle.
std::string_view byte_view(const V& input);
std::string_view byte_view(V&&) = delete;
V element_form(const V&);
V describe_value(const V&);
V form_candidate(P data, P spec);
V complete_record(V);
V allocate(const V& proto, const Shape& shape);
V cell(const V&, size_t);
void assign(V& target, size_t index, const V& source, size_t pos = 0);
V assemble(const Cells& cells, const Shape& outer, V empty = {});
V select_cells(const V& x, const Shape& shape, const std::vector<size_t>& indices);
V field(const V&, const std::string& name);
bool has(const V&, std::string_view key);
bool identical(const V&, const V&);
bool conforms(const V& x, const V& expected, Constraints& seen);
void check_form(const V& data, const V& pattern);
bool truth(const V& x);
int64_t index(const V& x);
size_t count(const V& x);
const std::string& string(const V& x);
std::string show(const V& x);
std::string type_name(const V& x);

// A scope holds pointers to individual handles across nested calls. Grow
// the page directory independently of the values so no such pointer moves.
// In particular, std::deque on MSVC allocates one block per large handle.
// Rewinding releases payloads at the scope boundary and keeps only a
// bounded amount of empty storage for the next call on this thread.
class HandleStack {
    // Live slots form one dense prefix. The stack height already
    // tracks their lifetime, so individual slots need no presence flag.
    union Slot {
        V value;
        Slot() noexcept {}
        ~Slot() {}
    };
    static constexpr size_t page = 128;
    std::vector<std::unique_ptr<Slot[]>> pages;
    static constexpr size_t directory_limit = 8192 / sizeof(decltype(pages)::value_type);
    size_t top = 0;

    // Only storage whose last handle expires in this thread can return
    // to the free list. The old number is destroyed before reuse.
    static constexpr unsigned limit = 32;
    std::shared_ptr<Storage> unused[limit];
    unsigned count = 0;
    void release(V&) noexcept;

    Slot& slot(size_t i) noexcept {
        return pages[i / page][i % page];
    }

  public:
    HandleStack() = default;
    HandleStack(const HandleStack&) = delete;
    HandleStack& operator=(const HandleStack&) = delete;
    ~HandleStack() {
        while (top)
            std::destroy_at(&slot(--top).value);
    }
    V integer(int64_t n);
    size_t size() const noexcept {
        return top;
    }
    // Stable for the lifetime of this thread's arena. Generated calls
    // can save the current height without a trip through the dispatcher.
    const size_t* position() const noexcept {
        return &top;
    }
    V& back() noexcept {
        assert(top);
        return slot(top - 1).value;
    }
    V& emplace_back(V&& value) {
        if (top / page == pages.size())
            pages.emplace_back(std::make_unique<Slot[]>(page));
        auto& handle = *std::construct_at(&slot(top).value, std::move(value));
        ++top;
        return handle;
    }
    void rewind(size_t mark) noexcept {
        assert(mark <= top);
        while (top > mark) {
            auto& handle = slot(--top).value;
            if (handle.kind == Kind::integer && handle.scalar() && count < limit)
                release(handle);
            std::destroy_at(&handle);
        }
        // Popping a page leaves its directory capacity behind. After
        // exceptional peaks, drop that allocation at the outer boundary.
        // Swapping with an empty vector cannot allocate during unwinding.
        if (!top && pages.capacity() > directory_limit)
            decltype(pages){}.swap(pages);
        else
            while (pages.size() > top / page + 2)
                pages.pop_back();
    }
};

// Every native call receives immutable, borrowed pointers. Values escaping a
// call or a test are retained by copying their shared storage handles.
struct Arena {
    HandleStack values;
    size_t current_index = unknown;
    size_t depth = 0;
    size_t passed = 0;
    std::string test;
};
extern thread_local Arena arena;
inline P keep(V x) {
    return &arena.values.emplace_back(std::move(x));
}
// A writable candidate is always supplied by a last-use wrapper. A
// differently shaped input, a broadcast scalar or a view cannot serve
// as the destination of a full pointwise pass.
inline V* destination(Kind k, const Shape& shape, V* slot) {
    if (slot && slot->kind == k && slot->shape == shape && slot->writable())
        return slot;
    return &arena.values.emplace_back(allocate(form(k), shape));
}
struct Scope {
    size_t mark = arena.values.size();
    size_t saved_index = arena.current_index;
    Scope() = default;
    Scope(const Scope&) = delete;
    // A native body may return a borrowed parameter, a literal or a
    // fresh temporary. Only the last handle in this frame can move.
    V take(P value) const {
        if (arena.values.size() > mark && value == &arena.values.back())
            return std::move(arena.values.back());
        return *value;
    }
    ~Scope() {
        arena.values.rewind(mark);
        arena.current_index = saved_index;
    }
};
template <class F> P result(Site site, F&& f) {
    return keep(at(site, std::forward<F>(f)));
}
} // namespace hap::rt
