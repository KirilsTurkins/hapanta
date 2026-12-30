#include "driver/link.hpp"
#include "driver/checkpoints.hpp"
#include "driver/process.hpp"
#include "workspace/snapshot.hpp"
#include "syntax/source.hpp"
#include "link/native.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <atomic>
#include <chrono>
#include <iostream>
#include <optional>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
void preflight_map(const Products& products, const fs::path& source) {
    const auto& map = products.debug_map;
    if (map.empty())
        return;
    if (same_file(map, source) || same_file(map, products.object) || same_file(map, products.executable) ||
        CompareStringOrdinal(map.extension().c_str(), -1, L".hap", -1, TRUE) == CSTR_EQUAL)
        throw std::invalid_argument("checkpoint map conflicts with a source or output file");
    preflight(map, nullptr, products.force);
}
struct Stage {
    fs::path dir, object, image, map, scratch;
    explicit Stage(const fs::path& dest) {
        const auto parent = dest.empty() ? fs::temp_directory_path() : fs::absolute(dest).parent_path();
        static std::atomic<unsigned> serial{};
        const auto id = std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()) +
                        L"-" + std::to_wstring(++serial);
        // GetTempPath can contain a DOS short name. The language
        // services key documents by their resolved path, so the path
        // given to an integration process must use that same spelling.
        dir = fs::canonical(parent) / (L"hapanta-" + id);
        if (!fs::create_directory(dir))
            throw std::runtime_error("cannot create staging directory");
        object = dir / "program.obj";
        image = dir / "program.exe";
        map = dir / "checkpoints.json";
    }
    ~Stage() {
        std::error_code ec;
        if (!scratch.empty()) {
            fs::remove_all(scratch, ec);
            if (ec)
                std::cerr << "cannot clean integration directory " << utf8(scratch) << '\n';
        }
        fs::remove(object, ec);
        fs::remove(image, ec);
        fs::remove(map, ec);
        fs::remove(dir, ec);
    }
};
void write(const fs::path& path, const obj::Bytes& data) {
    const auto n = obj::checked(data.size());
    const auto file =
        CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        throw std::runtime_error("cannot create " + utf8(path));
    DWORD written = 0;
    const auto ok = WriteFile(file, data.data(), n, &written, nullptr);
    if (!CloseHandle(file) || !ok || written != n)
        throw std::runtime_error("incomplete object write");
}
void publish(const fs::path& from, const fs::path& to, bool replace) {
    if (to.empty())
        return;
    // A just-created or just-read object may still have an open scanner
    // handle. Retry the rename only, never delete an existing destination.
    for (DWORD retry = 0;; ++retry) {
        if (MoveFileExW(from.c_str(), to.c_str(), replace ? MOVEFILE_REPLACE_EXISTING : 0))
            return;
        const DWORD error = GetLastError();
        if (retry >= 7 || (error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED))
            throw std::runtime_error("cannot publish " + utf8(to) + ", system error " +
                                     std::to_string(error));
        Sleep(5u << retry);
    }
}
} // namespace
int materialize(const Products& products, const fs::path& source, pipeline::NativeProgram&& binary,
                std::optional<release::Application>&& package, const machine::LocalMachine& machine) {
    const auto start = std::chrono::steady_clock::now();
    preflight_map(products, source);
    preflight(products.object, L".obj", products.force);
    preflight(products.executable, L".exe", products.force);
    Stage stage(products.executable.empty() ? products.object : products.executable);
    // The map can be on a different volume. Finish writing it locally
    // before publishing any output. Every rename replaces a whole file.
    std::optional<Stage> metadata;
    if (!products.debug_map.empty()) {
        metadata.emplace(products.debug_map);
        write_checkpoints(metadata->map, binary.program.debug);
    }
    if (!products.object.empty())
        write(stage.object, binary.object());
    if (products.link) {
        const auto* app = package ? &*package : nullptr;
        auto local = hap::linker::develop(std::move(binary), products.window, app, tools(), machine);
        if (products.support)
            *products.support = local.profile;
        write(stage.image, local.image);
    }
    // The caller's rvalue reference still owns any sections the linker
    // did not consume. Drop them before waiting on a running program.
    binary = {};
    // Support selection and provider checks were the last readers of the graph.
    package.reset();
    publish(stage.object, products.object, products.force);
    publish(stage.image, products.executable, products.force);
    if (metadata)
        publish(metadata->map, products.debug_map, products.force);
    if (products.run) {
        const auto linked = std::chrono::steady_clock::now();
        if (products.timings)
            std::cerr << "link "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(linked - start).count()
                      << " ms\n";
        if (!products.transcript)
            std::cout.flush();
        auto exe = products.executable.empty() ? stage.image : fs::absolute(products.executable);
        auto args = products.arguments;
        if (products.integration) {
            auto path = stage.dir / "scratch";
            if (!fs::create_directory(path))
                throw std::runtime_error("cannot create integration scratch directory");
            stage.scratch = path;
            args.insert(args.begin(), path.native());
        }
        const auto* cwd = products.working_directory.empty() ? nullptr : products.working_directory.c_str();
        const int status =
            execute(exe, args, products.integration ? stage.scratch.c_str() : cwd, products.transcript);
        if (products.timings)
            std::cerr << "execute "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now() - linked)
                             .count()
                      << " ms\n";
        return status;
    }
    return 0;
}
} // namespace hap::driver
