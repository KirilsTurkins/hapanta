#include "platform/posix/root.hpp"
#include "standard/data/providers.hpp"
#include "standard/data/unicode.hpp"
#include <array>
#include <cstring>
#include <sys/statvfs.h>
#include <sys/xattr.h>

namespace hap::rt::lib {
using namespace rooted;
namespace {
// Read attributes from the selected inode. Never reopen the original path
// for changes, including when a parent or the leaf is concurrently replaced.
struct Target {
    std::shared_ptr<Root> root;
    Location where;
    Descriptor fd;
    struct stat attr{};
    enum class Access { metadata, read, write };
    Target(const V& grant, const V& path, Access purpose = Access::metadata)
        : root(handle<Root>(grant)), where(*root, path) {
        if (!root->read || !where || (purpose == Access::write && !root->manage))
            return;
        if (purpose == Access::metadata) {
#ifdef __APPLE__
            fd = where.open(O_EVTONLY | O_NONBLOCK | O_NOCTTY);
#else
            fd = where.open(O_PATH);
#endif
        } else {
            fd = where.regular(purpose == Access::read ? O_RDONLY : O_WRONLY);
        }
        if (!fd || fstat(fd.fd, &attr) || !(S_ISREG(attr.st_mode) || S_ISDIR(attr.st_mode)) ||
            (purpose == Access::write && attr.st_nlink != 1))
            fd.close();
    }
};
std::string stored_path(int fd) {
#ifdef __APPLE__
    char name[PATH_MAX];
    return fcntl(fd, F_GETPATH, name) ? std::string{} : std::string(name);
#else
    std::array<char, 4096> name{};
    auto n = readlink(("/proc/self/fd/" + std::to_string(fd)).c_str(), name.data(), name.size());
    if (n < 0 || static_cast<size_t>(n) >= name.size())
        return {};
    return {name.data(), static_cast<size_t>(n)};
#endif
}
V attribute(const V& grant, const V& spec, bool write) {
    auto key = string(field(spec, "name"));
    if (key.empty() || key.size() > 255 ||
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") !=
            key.npos)
        return outcome("unavailable");
    Target t(grant, field(spec, "path"), Target::Access::read);
    if (!t.fd || (write && (!t.root->manage || t.attr.st_nlink != 1)))
        return outcome("unavailable");
    // Reserve the user namespace on both hosts. In particular callers cannot
    // write privileged metadata or select a platform ACL or quarantine key.
    auto name = "user." + key;
    auto file = t.fd.fd;
    if (write) {
        auto value = field(spec, "bytes");
        auto data = octet_view(value);
        if (data.size() > 65535)
            return outcome("range");
#ifdef __APPLE__
        int rc = data.empty() ? fremovexattr(file, name.c_str(), 0)
                              : fsetxattr(file, name.c_str(), data.data(), data.size(), 0, 0);
        bool absent = errno == ENOATTR;
#else
        int rc = data.empty() ? fremovexattr(file, name.c_str())
                              : fsetxattr(file, name.c_str(), data.data(), data.size(), 0);
        bool absent = errno == ENODATA;
#endif
        return !rc || (absent && data.empty()) ? outcome("changed") : outcome("unavailable");
    }
    Bytes data(65535);
#ifdef __APPLE__
    auto rc = fgetxattr(file, name.c_str(), data.data(), data.size(), 0, 0);
    if (rc < 0 && errno == ENOATTR)
        return outcome("missing");
#else
    auto rc = fgetxattr(file, name.c_str(), data.data(), data.size());
    if (rc < 0 && errno == ENODATA)
        return outcome("missing");
#endif
    if (rc < 0)
        return outcome("unavailable");
    data.resize(static_cast<size_t>(rc));
    return tag("bytes", stored(Kind::u8, std::move(data), vector_shape(static_cast<size_t>(rc))));
}
} // namespace
HAP_STD(input,Identity) {
    Target t(a, b);
    if (!t.fd)
        return diagnostic("inspectFailed");
    auto& st = t.attr;
    std::array<char, 16> id{};
    std::memcpy(id.data(), &st.st_ino, sizeof(st.st_ino));
    auto allocated = static_cast<uint64_t>(st.st_blocks) * 512;
    return tag("identity", record({{"volume", natural(static_cast<uint64_t>(st.st_dev))},
                                   {"id", bytes({id.data(), id.size()})},
                                   {"links", natural(st.st_nlink)},
                                   {"allocated", natural(allocated)},
                                   {"sparse", flag(S_ISREG(st.st_mode) && st.st_size > 0 &&
                                                   allocated < static_cast<uint64_t>(st.st_size))}}));
}
HAP_STD(input,Canonical) {
    Target t(a, b);
    if (!t.fd || !t.root->selected.empty())
        return diagnostic("inspectFailed");
    auto prefix = stored_path(t.root->directory.fd), name = stored_path(t.fd.fd);
    if (prefix.empty())
        return diagnostic("inspectFailed");
    if (prefix.back() != '/')
        prefix += '/';
    if (!name.starts_with(prefix) || invalid_utf8(name) != name.npos)
        return diagnostic("inspectFailed");
    // A deleted descriptor may have a synthetic name. Confirm the same
    // inode still exists beneath this root before reporting its spelling.
    name.erase(0, prefix.size());
    struct stat current{};
    if (name.empty() || name.front() == '/' || name.find("/../") != name.npos ||
        fstatat(t.where.parent.fd, t.where.name(), &current, AT_SYMLINK_NOFOLLOW) ||
        current.st_dev != t.attr.st_dev || current.st_ino != t.attr.st_ino)
        return diagnostic("inspectFailed");
    return tag("canonical", text(std::move(name)));
}
HAP_STD(input,Capacity) {
    auto root = handle<Root>(a);
    struct statvfs v{};
    if (!root->read || !root->selected.empty() || fstatvfs(root->directory.fd, &v))
        return outcome("unavailable");
    return tag("units", record({{"total", natural(v.f_blocks)},
                                {"available", natural(v.f_bavail)},
                                {"free", natural(v.f_bfree)},
                                {"bytes", natural(v.f_frsize ? v.f_frsize : v.f_bsize)}}));
}
HAP_STD(input,Security) {
    Target t(a, b);
    if (!t.fd)
        return outcome("unavailable");
    return tag("posix", record({{"uid", natural(t.attr.st_uid)},
                                {"gid", natural(t.attr.st_gid)},
                                {"mode", natural(t.attr.st_mode & 07777)}}));
}
HAP_STD(input,Access) {
    auto write = truth(field(b, "write"));
    Target t(a, field(b, "path"), write ? Target::Access::write : Target::Access::read);
    return tag("allowed", flag(bool(t.fd)));
}
HAP_STD(output,Protect) {
    Target t(a, field(b, "path"), Target::Access::read);
    if (!t.fd || !t.root->manage || t.attr.st_nlink != 1)
        return diagnostic("permissionsFailed");
    auto mode = t.attr.st_mode & 0777;
    mode = truth(field(b, "readOnly")) ? mode & ~0222 : mode | S_IWUSR;
    return !fchmod(t.fd.fd, mode) ? outcome("changed") : diagnostic("permissionsFailed");
}
HAP_STD(output,HardLink) {
    Target t(a, field(b, "from"));
    Location to(*t.root, field(b, "to"));
    if (!t.fd || !t.root->manage || !to || !S_ISREG(t.attr.st_mode) || t.attr.st_nlink != 1)
        return diagnostic("linkFailed");
#ifdef __APPLE__
    int rc = linkat(t.where.parent.fd, t.where.name(), to.parent.fd, to.name(), 0);
#else
    // A procfs descriptor names the pinned source even after a rename.
    auto from = "/proc/self/fd/" + std::to_string(t.fd.fd);
    int rc = linkat(AT_FDCWD, from.c_str(), to.parent.fd, to.name(), AT_SYMLINK_FOLLOW);
#endif
    return !rc ? outcome("linked") : diagnostic("linkFailed");
}
HAP_STD(output,SymbolicLink) {
    auto root = handle<Root>(a);
    Location where(*root, field(b, "path"));
    auto name = string(field(b, "target"));
    if (!root->manage || !where || !valid_segment(name) || name.size() > 255 ||
        symlinkat(name.c_str(), where.parent.fd, where.name()))
        return diagnostic("linkFailed");
    return outcome("linked");
}
HAP_STD(input,LinkTarget) {
    auto root = handle<Root>(a);
    Location where(*root, b);
    if (!root->read || !where)
        return outcome("unavailable");
    std::array<char, 4096> buf{};
    auto n = readlinkat(where.parent.fd, where.name(), buf.data(), buf.size());
    if (n <= 0 || static_cast<size_t>(n) >= buf.size())
        return outcome("unavailable");
    std::string target(buf.data(), static_cast<size_t>(n));
    if (invalid_utf8(target) != target.npos)
        return outcome("unavailable");
    return tag("link",
               record({{"relative", flag(target.front() != '/')}, {"target", text(std::move(target))}}));
}
HAP_STD(input,Attribute){
    return attribute(a, b, false);
}
HAP_STD(output,SetAttribute){
    return attribute(a, b, true);
}
} // namespace hap::rt::lib
