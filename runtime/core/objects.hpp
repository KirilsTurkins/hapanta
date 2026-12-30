#pragma once

#include <memory>

namespace hap::rt::detail {
// Records and the shared owners of immutable values allocate one object
// at a time. Reuse only raw storage returned by allocator_traits after
// the complete object (including any weak owner) has been destroyed.
// Each bin holds at most 8 KiB of blocks on the releasing thread.
template <class T> class ObjectAllocator {
    static constexpr size_t limit = 8192 / sizeof(T);
    struct Bin;
    static inline thread_local Bin* active = nullptr;
    static inline thread_local bool closed = false;
    struct Bin {
        size_t used = 0;
        T* spare[limit ? limit : 1];
        ~Bin() {
            active = nullptr;
            closed = true;
            while (used)
                std::allocator<T>{}.deallocate(spare[--used], 1);
        }
    };
    static Bin* open() {
        if (closed)
            return nullptr;
        thread_local Bin bin;
        return active = &bin;
    }

  public:
    using value_type = T;
    ObjectAllocator() noexcept = default;
    template <class U> ObjectAllocator(const ObjectAllocator<U>&) noexcept {}
    template <class U> bool operator==(const ObjectAllocator<U>&) const noexcept {
        return true;
    }
    [[nodiscard]] T* allocate(size_t count) {
        if (count == 1 && limit) {
            auto* bin = active ? active : open();
            if (bin && bin->used)
                return bin->spare[--bin->used];
        }
        return std::allocator<T>{}.allocate(count);
    }
    void deallocate(T* p, size_t count) noexcept {
        // A thread that never allocates this type (including a thread
        // doing final cleanup) never creates a bin just to release it.
        if (count == 1 && active && active->used < limit)
            active->spare[active->used++] = p;
        else
            std::allocator<T>{}.deallocate(p, count);
    }
};
} // namespace hap::rt::detail
