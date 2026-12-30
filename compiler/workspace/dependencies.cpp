#include "workspace/dependencies.hpp"
#include "workspace/guard.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <optional>
#include <system_error>

namespace hap::workspace::dist {
namespace fs = std::filesystem;
using namespace artifact;
namespace {
// No part of the cache can direct a fetch outside the owning workspace.
bool present(const fs::path& path, bool directory = false) {
#ifdef _WIN32
    const auto flags = GetFileAttributesW(path.c_str());
    if (flags == INVALID_FILE_ATTRIBUTES) {
        const auto error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
            return false;
        throw std::system_error(static_cast<int>(error), std::system_category(),
                                "cannot inspect " + utf8(path));
    }
    if ((flags & FILE_ATTRIBUTE_REPARSE_POINT) || !!(flags & FILE_ATTRIBUTE_DIRECTORY) != directory)
#else
    const auto type = fs::symlink_status(path).type();
    if (type == fs::file_type::not_found)
        return false;
    if (type != (directory ? fs::file_type::directory : fs::file_type::regular))
#endif
        throw std::invalid_argument("unexpected file type or link in library cache: " + utf8(path));
    return true;
}
void folder(const fs::path& path, bool create) {
    if (!present(path, true) && create) {
        fs::create_directory(path);
        if (!present(path, true))
            throw std::runtime_error("could not create library cache " + utf8(path));
    }
}
fs::path location(const fs::path& root, const std::string& sha, bool create) {
    auto path = root / ".hapanta";
    folder(path, create);
    path /= "libraries";
    folder(path, create);
    path /= sha;
    folder(path, create);
    return path;
}
bool matches(const fs::path& path, View expected) {
    return present(path) && fs::file_size(path) == expected.size() &&
           std::ranges::equal(read(path, expected.size()), expected);
}
void write(const fs::path& path, View data) {
    if (!matches(path, data))
        publish(path, data);
}
[[noreturn]] void missing(const std::string& reason) {
    throw std::invalid_argument(reason + ". Run hapanta fetch in the workspace");
}

} // namespace
Guard::Guard(const fs::path& root, Operation operation) {
    const auto cache = root / ".hapanta";
    folder(cache, true);
    const auto path = cache / (operation == Operation::build ? "build.guard" : "restore.guard");
    const auto message = operation == Operation::build
                             ? "cannot acquire workspace build lock. Retry after the other build ends"
                             : "cannot begin lock update. Retry hapanta fetch";
    (void)present(path);
#ifdef _WIN32
    handle = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), message);
#else
    handle = open(path.c_str(), O_CREAT | O_NOFOLLOW | O_CLOEXEC | O_RDWR, 0600);
    if (handle < 0 || flock(handle, LOCK_EX | LOCK_NB)) {
        const int result = errno;
        if (handle >= 0)
            close(handle);
        throw std::system_error(result, std::generic_category(), message);
    }
#endif
}
Guard::~Guard() {
#ifdef _WIN32
    CloseHandle(handle);
#else
    close(handle);
#endif
}
namespace {
constexpr size_t max_lock = 1024 * 1024;
std::optional<Bytes> lock_content(const fs::path& file) {
    if (!present(file))
        return {};
    if (fs::file_size(file) > max_lock)
        throw std::invalid_argument("workspace.lock exceeds 1 MiB");
    return read(file, max_lock);
}

class Resolution {
    const Workspace& workspace;
    Query* snapshot;
    const Restore* restore;
    fs::path root;
    Pins previous;
    Installation result;
    std::set<std::string> active;
    std::map<std::string, std::string> requested_by;
    std::map<std::string, Bytes> pending;
    size_t total = 0;

    bool exists(const fs::path& path) const {
        const bool on_disk = present(path);
        return snapshot ? snapshot->exists(path) : on_disk;
    }
    bool locked() const {
        return !restore || restore->locked;
    }
    const Pin* selection(const Pin& pin) const {
        const auto saved = previous.find(pin.name);
        if (saved != previous.end() && saved->second.release == pin.release) {
            if (!pin.sha256.empty() && pin.sha256 != saved->second.sha256)
                throw std::invalid_argument("conflicting SHA-256 for immutable release " + pin.name);
            return &saved->second;
        }
        if (locked()) {
            if (saved != previous.end())
                missing("workspace.lock is out of date. Found conflicting exact releases for " + pin.name +
                        " in workspace.lock (" + saved->second.release + ") and the request (" + pin.release +
                        ")");
            missing("workspace.lock is missing or out of date for " + pin.name);
        }
        return nullptr;
    }
    Bytes acquire(Pin& pin) {
        if (const auto* saved = selection(pin)) {
            pin.sha256 = saved->sha256;
            const auto path = location(root, pin.sha256, false) / "library.hlib";
            if (exists(path) && fs::file_size(path) <= max_archive) {
                auto bytes = read(path, max_archive);
                if (hex(sha256(bytes)) == pin.sha256)
                    return bytes;
                if (!restore || !restore->download)
                    missing("cached library SHA-256 mismatch for " + pin.name);
            }
        }
        if (!restore)
            missing("missing cached library " + pin.name);
        if (!restore->download)
            missing("offline cache miss for " + pin.name);
        auto bytes = restore->download(pin);
        if (bytes.size() > max_archive)
            throw std::invalid_argument("library exceeds 64 MiB");
        const auto actual = hex(sha256(bytes));
        if (!pin.sha256.empty() && pin.sha256 != actual)
            throw std::invalid_argument("downloaded SHA-256 mismatch for " + pin.name);
        pin.sha256 = actual;
        result.downloaded.insert(pin.name);
        return bytes;
    }

    static void agree(const Pin& pin, const std::string& parent, const Pin& prior, const std::string& other) {
        if (pin.release != prior.release)
            throw std::invalid_argument("conflicting exact releases for " + pin.name + ". " + other +
                                        " requires " + prior.release + " and " + parent + " requires " +
                                        pin.release);
        if (!pin.sha256.empty() && !prior.sha256.empty() && pin.sha256 != prior.sha256)
            throw std::invalid_argument("conflicting SHA-256 for immutable release " + pin.name +
                                        " required by " + other + " and " + parent);
    }
    void visit(Pin pin, const std::string& parent) {
        // A transitive edge may be encountered before a direct pin in
        // sort order. Never download a release the workspace contradicts.
        if (const auto it = workspace.libraries.find(pin.name); it != workspace.libraries.end())
            agree(pin, parent, it->second, "workspace.hap");
        if (active.contains(pin.name))
            throw std::invalid_argument("library dependency cycle at " + pin.name);
        if (auto match = result.pins.find(pin.name); match != result.pins.end()) {
            agree(pin, parent, match->second, requested_by.at(pin.name));
            return;
        }
        if (workspace.packages.contains(pin.name))
            throw std::invalid_argument("library " + pin.name + " conflicts with a workspace package");
        if (active.size() >= 64 || result.pins.size() >= max_libraries)
            throw std::invalid_argument("library graph exceeds 64 levels or 256 libraries");
        auto bytes = acquire(pin);
        if (bytes.size() > maximum - total)
            throw std::invalid_argument("library graph exceeds 256 MiB");
        total += bytes.size();
        auto archive = decode(bytes, location(root, pin.sha256, false));
        if (archive.name != pin.name || archive.version != asset(pin.release).version)
            throw std::invalid_argument("library identity mismatch. Expected " + pin.name + " " +
                                        asset(pin.release).version + ", found " + archive.name + " " +
                                        archive.version);
        requested_by.emplace(pin.name, parent);
        result.pins.emplace(pin.name, pin);
        if (result.downloaded.contains(pin.name))
            pending.emplace(pin.sha256, std::move(bytes));
        for (auto& [name, member] : archive.members) {
            if (workspace.packages.contains(name) || !result.packages.emplace(name, std::move(member)).second)
                throw std::invalid_argument("library package conflict for " + name);
        }
        active.insert(pin.name);
        for (const auto& [_, dep] : archive.dependencies)
            visit(dep, pin.name);
        active.erase(pin.name);
    }

    void materialize() {
        for (const auto& [_, pin] : result.pins) {
            const auto base = location(root, pin.sha256, true);
            if (const auto found = pending.find(pin.sha256); found != pending.end())
                write(base / "library.hlib", found->second);
        }
        for (const auto& [_, member] : result.packages) {
            const auto& dir = member.info.directory;
            folder(dir, true);
            write(dir / "package.hap", view(package_text(member.info)));
            for (const auto& [stem, source] : member.sources)
                write(dir / path_from_utf8(stem + ".hap"), view(source));
        }
    }

  public:
    Resolution(const Workspace& workspace, Query* snapshot, const Restore* restore)
        : workspace(workspace), snapshot(snapshot), restore(restore), root(workspace.file.parent_path()) {}

    Installation run() {
        if (workspace.file.empty()) {
            if (restore)
                throw std::invalid_argument("no workspace.hap in this directory or its parents");
            return {};
        }
        if (restore)
            workspace.check_needs();
        const auto file = root / "workspace.lock";
        std::optional<Bytes> original;
        if (snapshot) {
            if (exists(file)) {
                if ((present(file) && fs::file_size(file) > max_lock) ||
                    snapshot->source(file).text.size() > max_lock)
                    throw std::invalid_argument("workspace.lock exceeds 1 MiB");
                previous = dist::locked(manifest::metadata(file, snapshot));
            }
        } else {
            original = lock_content(file);
            if (original)
                previous = dist::locked(
                    manifest::metadata(Source{utf8(file), std::string(original->begin(), original->end())}));
        }
        // A later invalid direct pin must not trigger earlier downloads
        // (including authenticated requests) just because of sort order.
        if (restore && restore->download)
            for (const auto& [_, dependency] : workspace.libraries)
                (void)selection(dependency);
        for (const auto& [_, dependency] : workspace.libraries)
            visit(dependency, "workspace.hap");
        result.changed = previous != result.pins;
        if (locked() && result.changed)
            missing("workspace.lock does not match the complete dependency graph");
        if (restore) {
            // Validate the entire graph, then install immutable bytes. The
            // lock is the only mutable pointer and is always published last.
            materialize();
            std::optional<Guard> publisher;
            if (result.changed)
                publisher.emplace(root, Guard::Operation::restore);
            if (declarations(manifest::metadata(workspace.file)) != workspace.libraries)
                throw std::invalid_argument("workspace.hap changed during restore. Retry hapanta fetch");
            if (lock_content(file) != original)
                throw std::invalid_argument("workspace.lock changed during restore. Retry hapanta fetch");
            if (result.changed)
                publish(file, view(lock_text(result.pins)), original.has_value());
        } else {
            for (const auto& [_, member] : result.packages) {
                folder(member.info.directory, false);
                verify_file(member.info.directory / "package.hap", package_text(member.info), snapshot);
            }
        }
        return std::move(result);
    }
};
} // namespace

void verify_file(const fs::path& path, std::string_view expected, Query* snapshot) {
    const auto disk = present(path);
    const bool exists = snapshot ? snapshot->exists(path) : disk;
    if (!disk || !exists ||
        (snapshot ? fs::file_size(path) != expected.size() || snapshot->source(path).text != expected
                  : !matches(path, view(expected))))
        missing("missing or modified cached library source " + utf8(path));
}

Installation installed(const Workspace& workspace, Query* snapshot) {
    return Resolution(workspace, snapshot, nullptr).run();
}

Installation fetch(const Workspace& workspace, const Restore& options) {
    return Resolution(workspace, nullptr, &options).run();
}
} // namespace hap::workspace::dist
