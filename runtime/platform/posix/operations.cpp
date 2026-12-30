#include "standard/system/system.hpp"
#include "platform/posix/time.hpp"

#include <cerrno>
#include <cstring>
#include <time.h>
#include <unistd.h>

namespace hap::rt::lib {
// The trusted clock and file operations have one fixed ABI at the
// generated-code boundary. A user value never contains a descriptor.
namespace {
int32_t deliver(void* out, uint64_t bits) {
    std::memcpy(out, &bits, sizeof(bits));
    return 1;
}
template <class F> int32_t transfer(void* file, void* buffer, uint32_t size, uint32_t* done, F op) {
    ssize_t n;
    do {
        n = op(*static_cast<int*>(file), buffer, size);
    } while (n < 0 && errno == EINTR);
    if (n < 0)
        return 0;
    *done = static_cast<uint32_t>(n);
    return 1;
}
} // namespace

HAP_ENTRY int32_t hp_posix_wall(void*, void* out, uint32_t, uint32_t*) {
    timespec now{};
    uint64_t ticks;
    if (clock_gettime(CLOCK_REALTIME, &now) || !host_ticks(now.tv_sec, now.tv_nsec, ticks))
        return 0;
    return deliver(out, ticks);
}
HAP_ENTRY int32_t hp_posix_counter(void*, void* out, uint32_t, uint32_t*) {
    timespec now{};
    if (clock_gettime(CLOCK_MONOTONIC, &now) || now.tv_sec < 0 ||
        now.tv_sec > (INT64_MAX - now.tv_nsec) / 1000000000)
        return 0;
    return deliver(out, static_cast<uint64_t>(now.tv_sec * 1000000000 + now.tv_nsec));
}
HAP_ENTRY int32_t hp_posix_frequency(void*, void* out, uint32_t, uint32_t*) {
    return deliver(out, 1000000000);
}
HAP_ENTRY int32_t hp_posix_read(void* file, void* buffer, uint32_t size, uint32_t* done) {
    return transfer(file, buffer, size, done, ::read);
}
HAP_ENTRY int32_t hp_posix_write(void* file, void* buffer, uint32_t size, uint32_t* done) {
    return transfer(file, buffer, size, done, ::write);
}
HAP_ENTRY int32_t hp_posix_flush(void* file, void*, uint32_t, uint32_t*) {
    int result;
    do {
        result = ::fsync(*static_cast<int*>(file));
    } while (result == -1 && errno == EINTR);
    return result == 0;
}
HAP_ENTRY int32_t hp_posix_close(void* file, void*, uint32_t, uint32_t*) {
    // close releases the descriptor even on EINTR. Never retry a reused slot.
    return ::close(std::exchange(*static_cast<int*>(file), -1)) == 0;
}
} // namespace hap::rt::lib
