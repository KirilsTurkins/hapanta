#pragma once
#include "platform/posix/descriptor.hpp"
#include "standard/data/scope.hpp"
#include <filesystem>
#include <span>

namespace hap::rt::lib::posix {
struct Pipe {
    Descriptor reader, writer;
    Pipe();
};
void nonblocking(int fd);
char** process_environment();

// One launch authority, one process group. Only the exact descriptors in
// handles survive exec, mapped in order from standard input upwards.
class Child {
    Descriptor lifetime;
    pid_t guardian = -1, pid = -1;
    int code = -1;

  public:
    Child() = default;
    Child(const Child&) = delete;
    Child& operator=(const Child&) = delete;
    ~Child();
    void launch(const std::filesystem::path& executable, const Strings& args,
                const std::filesystem::path& directory, const Strings* environment,
                std::span<const int> handles);
    bool finished();
    void terminate() noexcept;
    int status() const {
        return code;
    }
};
} // namespace hap::rt::lib::posix
