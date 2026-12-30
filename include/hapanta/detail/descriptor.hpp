#pragma once
#include <cerrno>
#include <system_error>
#include <unistd.h>

namespace hap::posix {
class Descriptor {
    int fd;

  public:
    explicit Descriptor(int handle, const char* operation) : fd(handle) {
        if (fd < 0)
            throw std::system_error(errno, std::generic_category(), operation);
    }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    ~Descriptor() {
        close(fd);
    }
    int get() const {
        return fd;
    }
};
} // namespace hap::posix
