#include "platform/posix/descriptor.hpp"
#include "platform/posix/ready.hpp"
#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#include <fcntl.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <termios.h>
#include <IOKit/serial/ioss.h>
#else
#include <asm/termbits.h>
#endif

namespace hap::rt::lib {
namespace {
#ifdef __APPLE__
using Attributes = termios;
bool capture(int fd, Attributes& state) {
    return !tcgetattr(fd, &state);
}
bool apply(int fd, Attributes& state) {
    return !tcsetattr(fd, TCSANOW, &state);
}
#else
using Attributes = termios2;
bool capture(int fd, Attributes& state) {
    return !ioctl(fd, TCGETS2, &state);
}
bool apply(int fd, Attributes& state) {
    return !ioctl(fd, TCSETS2, &state);
}
#endif
struct SerialPort final : Opaque {
    std::string path;
};
struct SerialSession final : Opaque {
    posix::Descriptor file;
    Attributes saved{};
    std::chrono::milliseconds timeout{};
    bool changed = false;
    bool close() {
        bool ok = true;
        if (std::exchange(changed, false))
            ok = apply(file.fd, saved);
        return file.close() && ok;
    }
    ~SerialSession() {
        close();
    }
    bool configure(const V& options) {
        struct stat st{};
        if (!file || fstat(file.fd, &st) || !S_ISCHR(st.st_mode) || flock(file.fd, LOCK_EX | LOCK_NB) ||
            !capture(file.fd, saved))
            return false;
        timeout = std::chrono::milliseconds(count(field(options, "timeoutMs")));
        auto speed = static_cast<speed_t>(count(field(options, "baud")));
        auto mode = saved;
        mode.c_iflag = 0;
        mode.c_oflag = 0;
        mode.c_lflag = 0;
        mode.c_cflag = CREAD | CLOCAL | (count(field(options, "bits")) == 7 ? CS7 : CS8);
        if (truth(field(options, "two")))
            mode.c_cflag |= CSTOPB;
        auto parity = count(field(options, "parity"));
        if (parity) {
            mode.c_cflag |= PARENB;
            if (parity == 1)
                mode.c_cflag |= PARODD;
            mode.c_iflag |= INPCK;
        }
        mode.c_cc[VMIN] = 1;
        mode.c_cc[VTIME] = 0;
#ifdef __APPLE__
        changed = true;
        if (!cfsetspeed(&mode, speed) && apply(file.fd, mode))
            return true;
        if (cfsetspeed(&mode, B9600))
            return false;
        return apply(file.fd, mode) && !ioctl(file.fd, IOSSIOSPEED, &speed);
#else
        mode.c_cflag |= BOTHER;
        mode.c_ispeed = mode.c_ospeed = speed;
        changed = true;
        return apply(file.fd, mode);
#endif
    }
};
} // namespace
HAP_GRANT(serial) {
    require(value.starts_with("/dev/") && value.size() > 5 && value.size() < 1024 && value.back() != '/' &&
                value.find("/../") == value.npos && !value.ends_with("/..") &&
                value.find("/./") == value.npos && !value.ends_with("/.") && value.find("//") == value.npos,
            "expected serial=/dev/<device>");
    auto port = std::make_shared<SerialPort>();
    port->path = value;
    return resource(port);
}
HAP_STD(serial,Open){
    auto port = handle<SerialPort>(a);
    auto session = std::make_shared<SerialSession>();
    session->file = posix::Descriptor(
        ::open(port->path.c_str(), O_CLOEXEC | O_NOCTTY | O_NONBLOCK | O_NOFOLLOW | O_RDWR));
    if (!session->configure(b))
        return outcome("unavailable");
    return tag("opened", resource(session));
}
HAP_STD(serial,Transfer){
    auto s = handle<SerialSession>(a);
    const bool sending = has(b, "bytes");
    const auto value = field(b, sending ? "bytes" : "count");
    const auto size = sending ? octet_view(value).size() : count(value);
    if (size > 65536)
        return outcome("range");
    if (!size)
        return sending ? tag("written", natural(0)) : outcome("timeout");
    Bytes data(sending ? 0 : size);
    auto deadline = Monotonic::now() + s->timeout;
    const auto failure = sending ? "writeFailed" : "readFailed";
    for (;;) {
        int state = posix::ready(s->file.fd, sending ? POLLOUT : POLLIN, deadline);
        if (state == 0)
            return sending ? outcome(failure) : outcome("timeout");
        if (state < 0)
            return outcome(failure);
        auto n =
            sending ? write(s->file.fd, octet_view(value).data(), size) : read(s->file.fd, data.data(), size);
        if (n < 0 && (errno == EINTR || errno == EAGAIN) && Monotonic::now() < deadline)
            continue;
        if (n <= 0)
            return outcome(failure);
        if (sending)
            return tag("written", natural(n));
        data.resize(n);
        return tag("bytes", stored(Kind::u8, std::move(data), vector_shape(n)));
    }
}
HAP_STD(serial,Close){
    return handle<SerialSession>(b)->close() ? outcome("closed") : tag("closeFailed", text("unavailable"));
}
} // namespace hap::rt::lib
