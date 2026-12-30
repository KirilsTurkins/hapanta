#pragma once

#include <hapanta/native.hpp>
#ifndef _WIN32
#include <sys/mman.h>
#include <unistd.h>
#endif

// End the requested span immediately before a protected page. Even
// one extra byte fetched on the final vector would cross the boundary.
struct Guard {
    static constexpr size_t capacity = 262144;
    uint8_t* mem{};
    const size_t room;
    explicit Guard(size_t reserved = capacity) : room(reserved) {
#ifndef _WIN32
        const long page = sysconf(_SC_PAGESIZE);
        if (page <= 0 || !room || room % page || room > SIZE_MAX - page)
            throw std::runtime_error("invalid guard page alignment");
        auto* base = mmap(nullptr, room + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (base == MAP_FAILED)
            throw std::runtime_error("cannot allocate guarded test data");
        mem = static_cast<uint8_t*>(base);
        if (mprotect(mem + room, page, PROT_NONE)) {
            munmap(base, room + page);
            throw std::runtime_error("cannot set a guard page");
        }
#else
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        mem = static_cast<uint8_t*>(
            VirtualAlloc(nullptr, room + info.dwPageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        DWORD prior;
        if (!mem)
            throw std::runtime_error("cannot allocate guarded test data");
        if (!VirtualProtect(mem + room, info.dwPageSize, PAGE_NOACCESS, &prior)) {
            VirtualFree(mem, 0, MEM_RELEASE);
            throw std::runtime_error("cannot set a guard page");
        }
#endif
    }
    Guard(const Guard&) = delete;
    ~Guard() {
#ifndef _WIN32
        munmap(mem, room + sysconf(_SC_PAGESIZE));
#else
        if (mem)
            VirtualFree(mem, 0, MEM_RELEASE);
#endif
    }
    template <class T> T* end(size_t n) {
        if (n > (room - 16) / sizeof(T))
            throw std::runtime_error("fixture too large");
        return reinterpret_cast<T*>(mem + room) - n;
    }
};
