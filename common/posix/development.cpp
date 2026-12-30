#include "common/development_wire.hpp"
#include <hapanta/detail/sha2.hpp>
#include <cerrno>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace hap::development {
namespace {
using wire::require;
struct State {
    int fd = -1;
    std::filesystem::path published;
    ~State() {
        if (fd < 0)
            return;
        if (!published.empty()) {
            struct stat open{}, named{};
            if (!fstat(fd, &open) && !lstat(published.c_str(), &named) && open.st_dev == named.st_dev &&
                open.st_ino == named.st_ino)
                unlink(published.c_str());
        }
        close(fd);
    }
};
// The short name fits Darwin's semaphore limit. The current effective
// user, project instance and single-use code all take part in the name.
std::string name(const std::string& instance, const std::string& code) {
    wire::pair(instance, code);
    auto id = std::to_string(geteuid()) + "." + instance + "." + code;
    digest_impl::Digest<digest_impl::Sha2<256>> h;
    h.update({reinterpret_cast<const uint8_t*>(id.data()), id.size()});
    auto digest = h.finish();
    constexpr char digits[] = "abcdefghijklmnopqrstuvwxyz234567";
    std::string value = "/hpa";
    unsigned v = 0, bits = 0;
    for (size_t i = 0; i < 16; ++i) {
        v = (v << 8) | digest[i];
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            value += digits[(v >> bits) & 31];
        }
    }
    value += digits[(v << (5 - bits)) & 31];
    return value;
}
struct Signal {
    std::string object;
    sem_t* semaphore = SEM_FAILED;
    explicit Signal(std::string label) : object(std::move(label)) {
        semaphore = sem_open(object.c_str(), O_CREAT | O_EXCL, 0600, 0);
        require(semaphore != SEM_FAILED, "cannot issue a development approval");
    }
    ~Signal() {
        sem_unlink(object.c_str());
        sem_close(semaphore);
    }
};
} // namespace
std::wstring current_sid() {
    return L"uid:" + std::to_wstring(geteuid());
}
Handle publish(const std::filesystem::path& file, const Connection& info) {
    auto data = wire::encode(info);
    auto writer = std::make_shared<State>();
    writer->fd = ::open(file.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, 0600);
    require(writer->fd >= 0, "development state is unavailable or the project is already running");
    writer->published = file;
    require(!flock(writer->fd, LOCK_EX | LOCK_NB), "cannot lock the project connection");
    size_t i = 0;
    while (i < data.size()) {
        auto n = write(writer->fd, data.data() + i, data.size() - i);
        if (n < 0 && errno == EINTR)
            continue;
        require(n > 0, "cannot publish project connection");
        i += static_cast<size_t>(n);
    }
    return writer;
}
Connection read(const std::filesystem::path& file) {
    State reader;
    reader.fd = ::open(file.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    require(reader.fd >= 0, "start the peer project first");
    struct stat s{};
    require(!fstat(reader.fd, &s) && S_ISREG(s.st_mode) && s.st_size > 0 &&
                uint64_t(s.st_size) <= wire::limit && s.st_nlink == 1 && s.st_uid == geteuid() &&
                !(s.st_mode & 0077),
            "invalid project connection file");
    require(flock(reader.fd, LOCK_SH | LOCK_NB) < 0 && errno == EWOULDBLOCK, "start the peer project first");
    std::string data(static_cast<size_t>(s.st_size), 0);
    for (size_t i = 0; i < data.size();) {
        auto n = ::read(reader.fd, data.data() + i, data.size() - i);
        if (n < 0 && errno == EINTR)
            continue;
        require(n > 0, "failed to read the project connection");
        i += static_cast<size_t>(n);
    }
    return wire::decode(data);
}
Handle challenge(const std::string& instance, const std::string& code) {
    return std::make_shared<Signal>(name(instance, code));
}
void approve(const std::string& instance, const std::string& code) {
    auto id = name(instance, code);
    auto signal = sem_open(id.c_str(), 0);
    require(signal != SEM_FAILED, "no matching local sign-in request");
    int status = sem_post(signal);
    sem_close(signal);
    require(!status, "cannot approve local sign-in");
}
bool approved(const Handle& handle) {
    int status;
    do {
        status = sem_trywait(static_cast<Signal*>(handle.get())->semaphore);
    } while (status && errno == EINTR);
    return status == 0;
}
} // namespace hap::development
