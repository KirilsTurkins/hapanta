#include "standard/data/exports.hpp"
#include "standard/security/grant.hpp"
#include "standard/system/process.hpp"
#include <chrono>
#include <filesystem>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <set>
#include <thread>
#ifdef _WIN32
#include "standard/desktop/windows.hpp"
#include <amsi.h>
#include <bcrypt.h>
#pragma comment(lib, "amsi.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace hap::rt::lib {
namespace {
namespace fs = std::filesystem;
using namespace std::chrono_literals;
struct Authority final : Opaque {};
std::string utf8(const fs::path& path) {
    auto u = path.generic_u8string();
    return {u.begin(), u.end()};
}
fs::path location(const std::string& value) {
    return fs::path(std::u8string(value.begin(), value.end()));
}
bool safe(const std::string& s) {
    return !s.empty() && s.find_first_of("\\:\r\n\t\"<>|?*") == s.npos && s.find('\0') == s.npos &&
           s.back() != '.' && s.back() != ' ';
}
struct Stage final : Opaque {
    std::mutex guard;
    fs::path scratch, target;
    std::set<std::string> executables;
    bool published = false;
    bool discard() {
        if (scratch.empty())
            return true;
        std::error_code ec;
        fs::remove_all(scratch, ec);
        if (!ec)
            scratch.clear();
        return !ec;
    }
    ~Stage() {
        discard();
    }
};

#ifdef _WIN32
#include "standard/system/deployment_windows.inc"
#else
#include "platform/posix/deployment.inc"
#endif
} // namespace

HAP_GRANT(deploy) {
    bare(value);
    return resource(std::make_shared<Authority>());
}
HAP_STD(deployment,Locations) {
    handle<Authority>(a);
    return record({{"programs", text(programs())}, {"suffix", text(suffix)}});
}
HAP_STD(deployment,Scan) {
    handle<Authority>(a);
#ifdef _WIN32
    const auto& data = field(b, "bytes");
    return scan(string(field(b, "name")), octet_view(data)) ? outcome("clean") : outcome("blocked");
#else
    return outcome("unsupported");
#endif
}
HAP_STD(deployment,Stage) {
    handle<Authority>(a);
    const auto name = string(b);
    if (name.empty() || name.find('\0') != name.npos || name.find_first_of("\r\n") != name.npos)
        return outcome("badPath");
    std::error_code ec;
    auto target = fs::absolute(location(name), ec).lexically_normal();
    if (ec || !safe(utf8(target.filename())))
        return outcome("badPath");
    if (fs::symlink_status(target, ec).type() != fs::file_type::not_found)
        return outcome("occupied");
    fs::create_directories(target.parent_path(), ec);
    if (ec)
        return outcome("createFailed");
    auto stage = std::make_shared<Stage>();
    stage->target = target;
    stage->scratch = temporary(target.parent_path());
    if (stage->scratch.empty())
        return outcome("createFailed");
    return tag("staged", record({{"token", resource(stage)},
                                 {"directory", text(utf8(stage->scratch))},
                                 {"destination", text(utf8(target))}}));
}
HAP_STD(deployment,Place) {
    auto stage = handle<Stage>(a);
    std::lock_guard lock(stage->guard);
    const auto name = string(field(b, "path"));
    const auto& bytes = field(b, "bytes");
    const bool executable = truth(field(b, "executable"));
    if (stage->scratch.empty() || !safe(name) || name.starts_with('/') || name.ends_with('/') ||
        name.find("//") != name.npos)
        return outcome("badPath");
    auto path = stage->scratch;
    auto relative = location(name);
    if (!relative.is_relative())
        return outcome("badPath");
    const auto target = path / relative;
    for (const auto& part : relative) {
        if (!safe(utf8(part)))
            return outcome("badPath");
        path /= part;
        if (path == target)
            break;
        std::error_code ec;
        fs::create_directory(path, ec);
        if (ec || !ordinary_directory(path))
            return outcome("createFailed");
    }
    if (!place(path, octet_view(bytes), executable))
        return outcome("writeFailed");
    if (executable && !relative.has_parent_path() && name.ends_with(suffix))
        stage->executables.insert(name);
    return outcome("placed");
}
HAP_STD(deployment,Run) {
    auto stage = handle<Stage>(a);
    std::lock_guard lock(stage->guard);
    const auto name = string(field(b, "program"));
    if (stage->scratch.empty() || !stage->executables.contains(name))
        return outcome("denied");
    Strings args;
    for (const auto& arg : items(field(b, "args"))) {
        auto word = string(arg);
        if (word.find('\0') != word.npos)
            return outcome("invalid");
        args.push_back(std::move(word));
    }
    try {
        auto r = run_child(stage->scratch / location(name), args, 1 << 20, 15min, stage->scratch);
        return tag(
            "captured",
            record({{"status", integer(r.status)}, {"stdout", bytes(r.output)}, {"stderr", bytes(r.error)}}));
    } catch (const Fault&) {
        throw;
    } catch (const std::exception&) {
        return outcome("childFailed");
    }
}
HAP_STD(deployment,Publish) {
    auto stage = handle<Stage>(a);
    std::lock_guard lock(stage->guard);
    if (stage->scratch.empty() || !publish(stage->scratch, stage->target))
        return outcome("publishFailed");
    stage->published = true;
    stage->scratch.clear();
    return outcome("published");
}
HAP_STD(deployment,Discard) {
    auto stage = handle<Stage>(a);
    std::lock_guard lock(stage->guard);
    return stage->discard() ? outcome("discarded") : outcome("cleanupFailed");
}
HAP_STD(deployment,AddPath) {
    auto stage = handle<Stage>(a);
    std::lock_guard lock(stage->guard);
    return stage->published && add_path(stage->target) ? outcome("configured") : outcome("pathFailed");
}
} // namespace hap::rt::lib
