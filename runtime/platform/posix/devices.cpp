#include "standard/security/grant.hpp"
#include "standard/system/streams.hpp"

#include <array>
#include <cerrno>
#include <fcntl.h>
#include <iostream>
#include <unistd.h>

namespace hap::rt::lib {
namespace {
struct Device final : Borrow {
    std::mutex guard;
    int fd;
    explicit Device(int slot) : fd(slot) {
        require(fcntl(fd, F_GETFD) != -1, "requested process stream unavailable");
    }
};

V input() {
    auto device = std::make_shared<Device>(STDIN_FILENO);
    return source(*device, [device](Site) -> SourceEvent {
        std::array<char, 16384> buffer{};
        for (;;) {
            context.poll();
            auto count = ::read(device->fd, buffer.data(), buffer.size());
            if (count > 0)
                return std::string(buffer.data(), static_cast<size_t>(count));
            if (!count)
                return outcome("end");
            if (errno != EINTR)
                return read_error(0, "read");
        }
    });
}

V output(int slot = STDOUT_FILENO) {
    auto device = std::make_shared<Device>(slot);
    auto& stream = slot == STDERR_FILENO ? std::cerr : std::cout;
    return sink(
        *device,
        [device, &stream](std::string_view data, Site) -> WriteReply {
            std::lock_guard lock(device->guard);
            stream.flush();
            size_t count = 0;
            while (count != data.size()) {
                context.poll();
                const auto sent =
                    ::write(device->fd, data.data() + count, std::min<size_t>(65536, data.size() - count));
                if (sent < 0 && errno == EINTR)
                    continue;
                if (sent <= 0)
                    return write_error(count, "write");
                count += static_cast<size_t>(sent);
            }
            return count;
        },
        [device, &stream](Site) {
            std::lock_guard lock(device->guard);
            stream.flush();
            return outcome(stream ? "flushed" : "flushFailed");
        });
}
} // namespace
#undef stdout
#undef stdin
HAP_GRANT(stdout) {
    bare(value);
    return output();
}
HAP_GRANT(stdin) {
    bare(value);
    return input();
}
HAP_GRANT(sink) {
    if (value == "stderr")
        return output(STDERR_FILENO);
    bare(value);
    return output();
}
HAP_GRANT(source) {
    bare(value);
    return input();
}
} // namespace hap::rt::lib
