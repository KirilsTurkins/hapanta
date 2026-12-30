#pragma once
#include <unistd.h>
#include <utility>
namespace hap::rt::lib::posix {
struct Descriptor {
    int fd = -1;
    Descriptor() = default;
    explicit Descriptor(int slot) : fd(slot) {}
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    Descriptor(Descriptor&& other) noexcept : fd(std::exchange(other.fd, -1)) {}
    Descriptor& operator=(Descriptor&& other) noexcept {
        if (&other != this) {
            close();
            fd = std::exchange(other.fd, -1);
        }
        return *this;
    }
    explicit operator bool() const {
        return fd >= 0;
    }
    bool close() {
        return fd < 0 || !::close(std::exchange(fd, -1));
    }
    ~Descriptor() {
        close();
    }
};
} // namespace hap::rt::lib::posix
