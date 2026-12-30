#pragma once

#ifdef _WIN32
#include "standard/desktop/windows.hpp"
#else
#include "standard/data/library.hpp"
#endif

#include <filesystem>
#include <mutex>
#include <optional>

namespace hap::rt::lib::tool {
struct Scratch {
    std::filesystem::path directory;
    Scratch();
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    ~Scratch();
};
std::string path_text(const std::filesystem::path& path);
#ifdef _WIN32
using PipeHandle = HANDLE;
#else
using PipeHandle = int;
#endif
std::optional<V> read_pipe(PipeHandle handle, std::string_view label, bool wait);
V failure(const std::string& message);

// A source client only needs the compiler location and protocol input.
// Only a debug port owns a child, its job and its checkpoint pipes.
class Port : public Opaque {
    std::mutex guard;

  public:
    const std::filesystem::path compiler;

    Port();
    std::unique_lock<std::mutex> claim();
    V input() const;
};
} // namespace hap::rt::lib::tool
