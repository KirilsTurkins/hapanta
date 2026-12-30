#include "standard/application/tool_port.hpp"
#include "standard/data/scope.hpp"

#include <array>
#include <atomic>
#ifndef _WIN32
#include <cerrno>
#include <poll.h>
#include <unistd.h>
#include <cstdlib>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

namespace hap::rt::lib {
namespace tool {
namespace fs = std::filesystem;

Scratch::Scratch() {
#ifdef _WIN32
    static std::atomic<unsigned> serial{};
    const auto parent = fs::temp_directory_path();
    for (unsigned tries = 0; tries < 16; ++tries) {
        auto name = L"hapanta-protocol-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                    std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(++serial);
        auto path = parent / name;
        if (fs::create_directory(path)) {
            directory = std::move(path);
            return;
        }
    }
#else
    auto name = (fs::temp_directory_path() / "hapanta-protocol-XXXXXX").string();
    if (mkdtemp(name.data())) {
        directory = std::move(name);
        return;
    }
#endif
    throw std::runtime_error("cannot create protocol scratch directory");
}
Scratch::~Scratch() {
    std::error_code ignored;
    for (const auto* file : {"snapshot", "program.exe", "program", "checkpoints"})
        fs::remove(directory / file, ignored);
    fs::remove(directory, ignored);
}

std::string path_text(const fs::path& path) {
#ifdef _WIN32
    return narrow(path.generic_wstring());
#else
    return path.native();
#endif
}
namespace {
fs::path sibling_compiler() {
#ifdef _WIN32
    std::wstring raw(32768, 0);
    const auto n = GetModuleFileNameW(nullptr, raw.data(), static_cast<DWORD>(raw.size()));
    require(n && n < raw.size(), "cannot locate the tool executable");
    raw.resize(n);
    return fs::path(raw).parent_path() / "hapanta.exe";
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::vector<char> image(size);
    require(size && !_NSGetExecutablePath(image.data(), &size), "cannot locate the tool executable");
    return fs::canonical(image.data()).parent_path() / "hapanta";
#else
    return fs::read_symlink("/proc/self/exe").parent_path() / "hapanta";
#endif
}
} // namespace

Port::Port() : compiler(sibling_compiler()) {}

std::unique_lock<std::mutex> Port::claim() {
    std::unique_lock lock(guard, std::try_to_lock);
    require(lock.owns_lock(), "protocol event port is in use");
    return lock;
}

V failure(const std::string& what) {
    return tag("failed", text(what));
}

std::optional<V> read_pipe(PipeHandle handle, std::string_view label, bool wait) {
#ifdef _WIN32
    if (!handle || handle == INVALID_HANDLE_VALUE)
        return outcome("end");
    DWORD available{};
    if (!wait && GetFileType(handle) == FILE_TYPE_PIPE) {
        if (!PeekNamedPipe(handle, nullptr, 0, nullptr, &available, nullptr))
            return outcome("end");
        if (!available)
            return std::nullopt;
    }
    std::array<char, 16384> data;
    DWORD size{};
    if (!ReadFile(handle, data.data(), static_cast<DWORD>(data.size()), &size, nullptr) || !size)
        return outcome("end");
    return tag(std::string(label), bytes({data.data(), size}));
#else
    if (handle < 0)
        return outcome("end");
    pollfd input{handle, POLLIN, 0};
    for (;;) {
        context.poll();
        auto ready = poll(&input, 1, wait ? 20 : 0);
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready < 0 || (input.revents & POLLNVAL))
            return outcome("end");
        if (!ready) {
            if (wait)
                continue;
            return std::nullopt;
        }
        std::array<char, 16384> data;
        auto got = ::read(handle, data.data(), data.size());
        if (got < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (got <= 0)
            return outcome("end");
        return tag(std::string(label), bytes({data.data(), static_cast<size_t>(got)}));
    }
#endif
}

V Port::input() const {
    context.poll();
#ifdef _WIN32
    return *read_pipe(GetStdHandle(STD_INPUT_HANDLE), "input", true);
#else
    return *read_pipe(STDIN_FILENO, "input", true);
#endif
}
} // namespace tool

} // namespace hap::rt::lib
