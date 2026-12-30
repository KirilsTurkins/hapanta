#include "platform/posix/ready.hpp"
#include "standard/data/providers.hpp"
#include "standard/data/unicode.hpp"
#include "standard/security/grant.hpp"
#include "standard/system/keyboard.hpp"
#include <array>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace hap::rt::lib {
namespace {
struct Terminal final : Opaque {
    // A timeout can split a UTF-8 scalar. A non-BMP scalar occupies two
    // calls, matching the public UTF-16 code unit contract.
    std::string partial;
    uint16_t trailing = 0;
};
bool restore_mode(const termios& saved) {
    while (tcsetattr(STDIN_FILENO, TCSANOW, &saved) < 0)
        if (errno != EINTR)
            return false;
    return true;
}
struct Restore {
    termios saved{};
    ~Restore() {
        restore_mode(saved);
    }
};
struct Screen final : Opaque {
    Keyboard keyboard;
    termios saved{};
    bool changed = false;
    bool close() {
        return !std::exchange(changed, false) || restore_mode(saved);
    }
    ~Screen() { close(); }
};
V character(unsigned code) {
    unsigned key = 0, modifiers = 0;
    if (code >= 'a' && code <= 'z')
        key = code - 'a' + 'A';
    else if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9') || code == 9 || code == 13 ||
             code == 27 || code == 32)
        key = code;
    else if (code == 127 || code == 8)
        key = 8;
    else if (code >= 1 && code <= 26) {
        key = 'A' + code - 1;
        modifiers = 8;
    }
    return tag("key", record({{"virtualKey", natural(key)},
                              {"unit", natural(code)},
                              {"repeat", natural(1)},
                              {"modifiers", natural(modifiers)}}));
}
} // namespace
HAP_GRANT(terminal) {
    bare(value);
    return resource(std::make_shared<Terminal>());
}
HAP_STD(terminal,Size){
    handle<Terminal>(a);
    winsize size{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) || !size.ws_col || !size.ws_row)
        return outcome("unavailable");
    return tag("dimensions", record({{"columns", natural(size.ws_col)}, {"rows", natural(size.ws_row)}}));
}
HAP_STD(terminal,Read){
    auto port = handle<Terminal>(a);
    Keyboard lock;
    if (!lock.acquired)
        return outcome("busy");
    if (port->trailing)
        return character(std::exchange(port->trailing, 0));
    termios saved{};
    if (tcgetattr(STDIN_FILENO, &saved))
        return outcome("unavailable");
    auto raw = saved;
    cfmakeraw(&raw);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw))
        return outcome("unavailable");
    Restore restore{saved};
    auto end = Monotonic::now() + std::chrono::milliseconds(count(b));
    auto& partial = port->partial;
    for (;;) {
        if (!partial.empty()) {
            unsigned char first = partial[0];
            size_t needed = first < 128   ? 1
                            : first < 194 ? 1
                            : first < 224 ? 2
                            : first < 240 ? 3
                            : first < 245 ? 4
                                          : 1;
            if (partial.size() >= needed) {
                size_t at = 0;
                auto cp = scalar_at(partial, at);
                partial.clear();
                if (cp < 0)
                    return character(0xfffd);
                if (cp <= 0xffff)
                    return character(cp);
                port->trailing = static_cast<uint16_t>(0xdc00 + ((cp - 0x10000) & 1023));
                return character(0xd800 + ((cp - 0x10000) >> 10));
            }
        }
        int state = posix::ready(STDIN_FILENO, POLLIN, end);
        if (state <= 0)
            return outcome(state ? "unavailable" : "timeout");
        char byte;
        auto got = read(STDIN_FILENO, &byte, 1);
        if (got < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (got != 1)
            return outcome("unavailable");
        if (!partial.empty() && (byte & 0xc0) != 0x80) {
            partial.assign(1, byte);
            return character(0xfffd);
        }
        partial.push_back(byte);
    }
}
HAP_STD(terminal,Open) {
    auto port = handle<Terminal>(a);
    auto screen = std::make_shared<Screen>();
    if (!screen->keyboard.acquired || port->trailing || !port->partial.empty())
        return outcome("busy");
    if (!isatty(STDOUT_FILENO) || tcgetattr(STDIN_FILENO, &screen->saved))
        return outcome("unavailable");
    auto raw = screen->saved;
    cfmakeraw(&raw);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw))
        return outcome("unavailable");
    screen->changed = true;
    return tag("opened", resource(screen));
}
HAP_STD(terminal,Poll) {
    handle<Screen>(a);
    auto end = Monotonic::now() + std::chrono::milliseconds(count(b));
    std::array<char, 4096> data;
    for (;;) {
        int state = posix::ready(STDIN_FILENO, POLLIN, end);
        if (state <= 0)
            return outcome(state ? "unavailable" : "timeout");
        auto n = read(STDIN_FILENO, data.data(), data.size());
        if (n < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (n <= 0)
            return outcome("unavailable");
        return tag("bytes", bytes({data.data(), static_cast<size_t>(n)}));
    }
}
HAP_STD(terminal,Close) {
    return handle<Screen>(b)->close() ? outcome("closed") : tag("closeFailed", text("terminal mode"));
}
} // namespace hap::rt::lib
