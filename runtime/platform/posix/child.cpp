#include "platform/posix/child.hpp"
#include "standard/data/library.hpp"
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>

#ifdef __APPLE__
#include <crt_externs.h>
#else
extern char** environ;
#endif
namespace hap::rt::lib::posix {
namespace {
void safe_fd(Descriptor& d) {
    if (d.fd < 5) {
        d = Descriptor(fcntl(d.fd, F_DUPFD_CLOEXEC, 5));
        require(bool(d), "cannot reserve a child descriptor");
    }
}
struct Actions {
    posix_spawn_file_actions_t value{};
    Actions() {
        require(!posix_spawn_file_actions_init(&value), "cannot initialize child files");
    }
    ~Actions() {
        posix_spawn_file_actions_destroy(&value);
    }
};
struct Attributes {
    posix_spawnattr_t value{};
    Attributes() {
        require(!posix_spawnattr_init(&value), "cannot initialize child settings");
    }
    ~Attributes() {
        posix_spawnattr_destroy(&value);
    }
};
void collect(pid_t process) noexcept {
    while (waitpid(process, nullptr, 0) < 0 && errno == EINTR) {
    }
}

// A sibling in the private group watches a close-on-exec lifetime pipe.
// On abnormal supervisor exit the kernel closes the last writer. The
// group leader is still alive at that point, so its id cannot be reused.
// Only async-signal-safe operations run between fork and _exit.
pid_t watch(Descriptor& lifetime) {
    Pipe pipe;
    auto limit = sysconf(_SC_OPEN_MAX);
    require(limit > 0, "cannot inspect descriptor limit");
    auto id = fork();
    require(id >= 0, "cannot create child lifetime guard");
    if (!id) {
        if (setpgid(0, 0) || getpgrp() != getpid() || dup2(pipe.reader.fd, 0) < 0)
            _exit(1);
#ifndef __APPLE__
        if (close_range(1, ~0u, 0))
#endif
            for (int i = 1; i < limit; ++i)
                ::close(i);
        char byte;
        while (::read(0, &byte, 1) < 0 && errno == EINTR) {
        }
        ::kill(0, SIGKILL);
        _exit(0);
    }
    lifetime = std::move(pipe.writer);
    if (setpgid(id, id) && getpgid(id) != id) {
        lifetime.close();
        collect(id);
        throw std::runtime_error("cannot assign child process group");
    }
    return id;
}
std::vector<char*> pointers(Strings& strings) {
    std::vector<char*> pointers;
    for (auto& s : strings) {
        require(s.find('\0') == s.npos, "NUL in child launch parameters");
        pointers.push_back(s.data());
    }
    pointers.push_back(nullptr);
    return pointers;
}
} // namespace

char** process_environment() {
#ifdef __APPLE__
    return *_NSGetEnviron();
#else
    return environ;
#endif
}
Pipe::Pipe() {
    int p[2];
#ifdef __APPLE__
    require(!pipe(p), "cannot create child pipe");
#else
    require(!pipe2(p, O_CLOEXEC), "cannot create child pipe");
#endif
    reader = Descriptor(p[0]);
    writer = Descriptor(p[1]);
#ifdef __APPLE__
    require(!fcntl(p[0], F_SETFD, FD_CLOEXEC) && !fcntl(p[1], F_SETFD, FD_CLOEXEC),
            "cannot protect child pipe");
#endif
    safe_fd(reader);
    safe_fd(writer);
}
void nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL);
    require(flags >= 0 && !fcntl(fd, F_SETFL, flags | O_NONBLOCK), "cannot configure child I/O");
}

void Child::launch(const std::filesystem::path& executable, const Strings& args,
                   const std::filesystem::path& directory, const Strings* environment,
                   std::span<const int> handles) {
    require(pid < 0 && guardian < 0 && executable.is_absolute() &&
                executable.native().find('\0') == std::string::npos &&
                directory.native().find('\0') == std::string::npos,
            "invalid child executable or directory");
    Strings words{executable.native()};
    words.insert(words.end(), args.begin(), args.end());
    auto argv = pointers(words);
    Strings vars = environment ? *environment : Strings{};
    auto env = pointers(vars);
    Actions actions;
    if (!directory.empty()) {
#if defined(__APPLE__) && __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ >= 260000
        int changed = posix_spawn_file_actions_addchdir(&actions.value, directory.c_str());
#else
        int changed = posix_spawn_file_actions_addchdir_np(&actions.value, directory.c_str());
#endif
        require(!changed, "cannot select child directory");
    }
    for (size_t i = 0; i < handles.size(); ++i)
        require(!posix_spawn_file_actions_adddup2(&actions.value, handles[i], static_cast<int>(i)),
                "cannot redirect child stream");
    short flags = POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF;
#ifdef __APPLE__
    flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;
#else
    require(!posix_spawn_file_actions_addclosefrom_np(&actions.value, static_cast<int>(handles.size())),
            "cannot isolate child files");
#endif
    Attributes attr;
    sigset_t empty, defaults;
    sigemptyset(&empty);
    sigemptyset(&defaults);
    sigaddset(&defaults, SIGPIPE);
    guardian = watch(lifetime);
    require(!posix_spawnattr_setsigmask(&attr.value, &empty) &&
                !posix_spawnattr_setsigdefault(&attr.value, &defaults) &&
                !posix_spawnattr_setpgroup(&attr.value, guardian) &&
                !posix_spawnattr_setflags(&attr.value, flags),
            "cannot protect child group");
    pid_t child = -1;
    require(!posix_spawn(&child, executable.c_str(), &actions.value, &attr.value, argv.data(),
                         environment ? env.data() : process_environment()),
            "cannot launch child process");
    pid = child;
}
bool Child::finished() {
    if (pid < 0)
        return true;
    int status = 0;
    auto done = waitpid(pid, &status, WNOHANG);
    if (!done || (done < 0 && errno == EINTR))
        return false;
    require(done == pid, "missing child status");
    code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    pid = -1;
    terminate();
    return true;
}
void Child::terminate() noexcept {
    lifetime.close();
    if (guardian > 0) {
        // A stopped guardian must also be released on explicit cancellation.
        ::kill(-guardian, SIGKILL);
        collect(std::exchange(guardian, -1));
    }
    if (pid > 0) {
        ::kill(pid, SIGKILL);
        collect(std::exchange(pid, -1));
        code = 128 + SIGKILL;
    }
}
Child::~Child() {
    terminate();
}
} // namespace hap::rt::lib::posix
