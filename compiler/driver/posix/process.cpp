#include "driver/process.hpp"

#include <cerrno>
#include <fcntl.h>
#include <mutex>
#include <spawn.h>
#include <sys/wait.h>
#include <system_error>
#include <unistd.h>
#ifdef __APPLE__
#include <crt_externs.h>
#include <mach-o/dyld.h>
#endif

namespace hap::driver {
namespace fs = std::filesystem;
fs::path compiler_image() {
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> path(size);
    if (!size || _NSGetExecutablePath(path.data(), &size))
        throw std::runtime_error("cannot find the installed compiler");
    return fs::canonical(path.data());
#else
    return fs::read_symlink("/proc/self/exe");
#endif
}
fs::path tools() {
    return compiler_image().parent_path();
}

namespace {
int spawn(std::vector<std::string> strings, const fs::path& cwd, char* const environment[],
          std::string* transcript = nullptr) {
    std::vector<char*> argv;
    for (auto& s : strings)
        argv.push_back(s.data());
    argv.push_back(nullptr);

    pid_t pid;
    // macOS has no pipe2. Keep creation, spawn and closing the parent writer
    // together so a parallel link or test cannot inherit another task's pipe.
    static std::mutex spawning;
    std::unique_lock lock(spawning);
    posix_spawn_file_actions_t actions;
    if (const auto result = posix_spawn_file_actions_init(&actions))
        throw std::system_error(result, std::generic_category(), "initialize child process");
#if defined(__APPLE__) && __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ >= 260000
    int error = cwd.empty() ? 0 : posix_spawn_file_actions_addchdir(&actions, cwd.c_str());
#else
    int error = cwd.empty() ? 0 : posix_spawn_file_actions_addchdir_np(&actions, cwd.c_str());
#endif
    int streams[2] = {-1, -1};
    if (!error && transcript) {
        if (pipe(streams) < 0)
            error = errno;
        // A caller may have closed a standard descriptor before launching us.
        for (auto& fd : streams) {
            if (!error && fd <= STDERR_FILENO) {
                const int replacement = fcntl(fd, F_DUPFD, STDERR_FILENO + 1);
                if (replacement < 0)
                    error = errno;
                else {
                    close(fd);
                    fd = replacement;
                }
            }
        }
        if (!error)
            error = posix_spawn_file_actions_addclose(&actions, streams[0]);
        if (!error)
            error = posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        if (!error)
            error = posix_spawn_file_actions_adddup2(&actions, streams[1], STDOUT_FILENO);
        if (!error)
            error = posix_spawn_file_actions_adddup2(&actions, streams[1], STDERR_FILENO);
        if (!error)
            error = posix_spawn_file_actions_addclose(&actions, streams[1]);
        if (!error && fcntl(streams[0], F_SETFD, FD_CLOEXEC) < 0)
            error = errno;
    }
    if (!error)
        error = posix_spawn(&pid, argv.front(), &actions, nullptr, argv.data(), environment);
    posix_spawn_file_actions_destroy(&actions);
    if (streams[1] >= 0)
        close(streams[1]);
    lock.unlock();
    if (error) {
        if (streams[0] >= 0)
            close(streams[0]);
        throw std::system_error(error, std::generic_category(), "execute " + strings.front());
    }
    if (transcript) {
        char buffer[8192];
        for (;;) {
            const auto count = read(streams[0], buffer, sizeof(buffer));
            if (!count)
                break;
            if (count > 0)
                capture(*transcript, buffer, static_cast<size_t>(count));
            else if (errno != EINTR) {
                error = errno;
                break;
            }
        }
        close(streams[0]);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR)
            throw std::system_error(errno, std::generic_category(), "wait for child process");
    if (error)
        throw std::system_error(error, std::generic_category(), "read task output");
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    throw std::runtime_error("unexpected child status");
}
} // namespace

int execute(const fs::path& executable, const std::vector<std::wstring>& arguments, const wchar_t* cwd,
            std::string* transcript) {
    std::vector<std::string> strings{fs::absolute(executable).native()};
    for (const auto& value : arguments)
        strings.push_back(fs::path(value).native());
#ifdef __APPLE__
    auto environment = *_NSGetEnviron();
#else
    auto environment = environ;
#endif
    return spawn(std::move(strings), cwd ? fs::path(cwd) : fs::path{}, environment, transcript);
}

int link_native(const fs::path& object, const fs::path& output, std::string* transcript) {
    // All paths are absolute and cross as separate arguments. The host
    // C++ driver only selects the CRT, system libraries and final linker.
    // Keep application PATH and compiler overrides out of that lookup.
    char search[] = "PATH=/usr/bin:/bin";
    char locale[] = "LC_ALL=C";
    char* environment[] = {search, locale, nullptr};
    const auto root = tools();
    std::vector<std::string> command{HAP_LINK_DRIVER,
#ifdef __APPLE__
                                     "-Wl,-dead_strip,-dead_strip_dylibs,-pie",
#else
                                     "-pie",
                                     "-pthread",
                                     "-Wl,--gc-sections,-z,relro,-z,now,-z,noexecstack,-z,text",
#endif
                                     "-o",
                                     output.native(),
                                     object.native(),
                                     (root / "libhap_core.a").native(),
                                     (root / "libhap_shapes.a").native()};
#ifdef __APPLE__
    // Resolve the actual archive members selected by the linker. A
    // headless client can use text, clipboard or accessibility code without
    // ever opening a window. Drop unused frameworks from the final image.
    command.insert(command.end(),
                   {"-framework", "AppKit", "-framework", "Foundation", "-framework", "CoreFoundation",
                    "-framework", "IOKit", "-framework", "Security", "-framework", "OpenDirectory"});
#else
    command.push_back("-ldl");
#endif
    return spawn(std::move(command), {}, environment, transcript);
}
} // namespace hap::driver
