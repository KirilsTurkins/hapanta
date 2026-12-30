#pragma once
#include "standard/data/scope.hpp"
#include <poll.h>

namespace hap::rt::lib::posix {
// Wait in small intervals so a cancelled request unwinds its scope even
// when the host never supplies input. Always make one attempt at zero ms.
inline int ready(int fd, short events, Monotonic::time_point end) {
    pollfd p{fd, events, 0};
    for (;;) {
        context.poll();
        auto left = std::chrono::ceil<std::chrono::milliseconds>(end - Monotonic::now()).count();
        auto n = poll(&p, 1, static_cast<int>(std::clamp<long long>(left, 0, 20)));
        if (n > 0)
            return p.revents & (events | POLLHUP) ? 1 : -1;
        if (n < 0 && errno != EINTR)
            return -1;
        if (Monotonic::now() >= end)
            return 0;
    }
}
} // namespace hap::rt::lib::posix
