#include "artifact/bytes.hpp"
#include "artifact/publish_posix.hpp"
#ifdef __APPLE__
#include <hapanta/detail/digest_macos.hpp>
#else
#include <hapanta/detail/digest_linux.hpp>
#endif

#include <atomic>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>

namespace hap::artifact {
namespace {
#ifdef __APPLE__
namespace provider = macos_host;
#else
namespace provider = linux_host;
#endif
using provider::Descriptor;
[[noreturn]] void error(const char* operation) {
    throw std::system_error(errno, std::generic_category(), operation);
}
timespec stamp(const struct stat& st) {
#ifdef __APPLE__
    return st.st_ctimespec;
#else
    return st.st_ctim;
#endif
}
struct stat status(int fd) {
    struct stat s{};
    if (fstat(fd, &s))
        error("inspect artifact");
    return s;
}
} // namespace

Digest sha256(View bytes) {
    return provider::sha256(bytes);
}

Bytes read(const std::filesystem::path& path, size_t limit) {
    Descriptor in(open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK), "open artifact");
    const auto initial = status(in.get());
    if (!S_ISREG(initial.st_mode) || initial.st_size < 0 || uint64_t(initial.st_size) > limit)
        throw std::invalid_argument("expected a bounded artifact file");
    Bytes out(static_cast<size_t>(initial.st_size));
    for (size_t offset = 0; offset < out.size();) {
        const auto n = ::read(in.get(), out.data() + offset, out.size() - offset);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0)
            error("read artifact");
        if (!n)
            throw std::runtime_error("incomplete artifact");
        offset += static_cast<size_t>(n);
    }
    const auto after = status(in.get());
    if (initial.st_size != after.st_size || stamp(initial).tv_sec != stamp(after).tv_sec ||
        stamp(initial).tv_nsec != stamp(after).tv_nsec)
        throw std::runtime_error("artifact changed while reading");
    return out;
}

void stage(const std::filesystem::path& path, View content) {
    Descriptor out(open(path.c_str(), O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_CREAT | O_EXCL, 0600),
                   "create staged artifact");
    try {
        while (!content.empty()) {
            const auto n = ::write(out.get(), content.data(), content.size());
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0)
                error("write staged artifact");
            if (!n)
                throw std::runtime_error("incomplete staged artifact");
            content = content.subspan(static_cast<size_t>(n));
        }
        if (fsync(out.get()))
            error("flush staged artifact");
    } catch (...) {
        unlink(path.c_str());
        throw;
    }
}

void publish(const std::filesystem::path& path, View content, bool replace) {
    static std::atomic_uint sequence{};
    auto pending = path;
    pending += ".partial-" + std::to_string(getpid()) + "-" + std::to_string(++sequence);
    stage(pending, content);
    if (commit_file(pending, path, replace)) {
        const int result = errno;
        unlink(pending.c_str());
        throw std::system_error(result, std::generic_category(), "publish artifact");
    }
}
} // namespace hap::artifact
