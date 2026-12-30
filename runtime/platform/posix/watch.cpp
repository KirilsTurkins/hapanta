#include "platform/posix/root.hpp"
#include "standard/data/providers.hpp"
#include "standard/data/unicode.hpp"
#include <chrono>
#ifdef __APPLE__
#include <dirent.h>
#include <map>
#include <sys/event.h>
#else
#include <array>
#include <poll.h>
#include <sys/inotify.h>
#endif

namespace hap::rt::lib {
using namespace rooted;
namespace {
using namespace std::chrono;
using Clock = steady_clock;
int remaining(Clock::time_point end) {
    return static_cast<int>(std::clamp<int64_t>(ceil<milliseconds>(end - Clock::now()).count(), 0, 20));
}
bool collect(Cells& changes, const std::string& name, unsigned action) {
    if (!valid_segment(name) || invalid_utf8(name) != name.npos || changes.size() >= 2048)
        return false;
    changes.push_back(record({{"name", text(name)}, {"action", natural(action)}}));
    return true;
}
#ifdef __APPLE__
// Directory vnode notifications coalesce. Keep a bounded, descriptor-relative
// inventory to recover child names, including content and metadata changes
// which do not always signal the parent. Never descend into a child.
using Snapshot = std::map<std::string, struct stat>;
bool inventory(int parent, Snapshot& result) {
    auto fd = beneath(parent, ".", O_RDONLY | O_DIRECTORY);
    if (!fd)
        return false;
    auto* raw = fdopendir(fd.fd);
    if (!raw)
        return false;
    fd.fd = -1;
    std::unique_ptr<DIR, decltype(&closedir)> dir(raw, closedir);
    for (;;) {
        errno = 0;
        auto* entry = readdir(dir.get());
        if (!entry)
            return !errno;
        std::string name(entry->d_name);
        if (name == "." || name == "..")
            continue;
        if (result.size() >= 65536 || !valid_segment(name) || invalid_utf8(name) != name.npos)
            return false;
        struct stat st{};
        if (fstatat(parent, name.c_str(), &st, AT_SYMLINK_NOFOLLOW))
            return false;
        result.emplace(std::move(name), st);
    }
}
bool compare(const Snapshot& before, const Snapshot& now, Cells& events) {
    using Key = std::pair<dev_t, ino_t>;
    std::map<Key, std::string> added;
    auto key = [](const struct stat& st) { return Key{st.st_dev, st.st_ino}; };
    for (auto& [name, st] : now) {
        auto it = before.find(name);
        if (it == before.end() || key(it->second) != key(st)) {
            if (!added.emplace(key(st), name).second)
                return false;
        }
    }
    for (auto& [name, old] : before) {
        auto it = now.find(name);
        if (it == now.end() || key(it->second) != key(old)) {
            auto move = added.find(key(old));
            if (move != added.end()) {
                if (!collect(events, name, 4) || !collect(events, move->second, 5))
                    return false;
                added.erase(move);
            } else if (!collect(events, name, 2))
                return false;
        } else {
            auto& cur = it->second;
            if ((old.st_size != cur.st_size || old.st_mode != cur.st_mode ||
                 old.st_mtimespec.tv_sec != cur.st_mtimespec.tv_sec ||
                 old.st_mtimespec.tv_nsec != cur.st_mtimespec.tv_nsec ||
                 old.st_ctimespec.tv_sec != cur.st_ctimespec.tv_sec ||
                 old.st_ctimespec.tv_nsec != cur.st_ctimespec.tv_nsec) &&
                !collect(events, name, 3))
                return false;
        }
    }
    for (const auto& item : added)
        if (!collect(events, item.second, 1))
            return false;
    return true;
}
V observe(int dir, Clock::time_point end) {
    Descriptor queue(kqueue());
    if (!queue || fcntl(queue.fd, F_SETFD, FD_CLOEXEC))
        return diagnostic("watchFailed");
    struct kevent registration{}, event{};
    EV_SET(&registration, dir, EVFILT_VNODE, EV_ADD | EV_CLEAR,
           NOTE_WRITE | NOTE_RENAME | NOTE_DELETE | NOTE_REVOKE, 0, nullptr);
    if (kevent(queue.fd, &registration, 1, nullptr, 0, nullptr) < 0)
        return diagnostic("watchFailed");
    Snapshot before;
    if (!inventory(dir, before))
        return outcome("overflow");
    for (;;) {
        context.poll();
        auto left = remaining(end);
        timespec timeout{0, left * 1000000L};
        int rc = kevent(queue.fd, nullptr, 0, &event, 1, &timeout);
        if (rc < 0 && errno == EINTR)
            continue;
        if (rc < 0 ||
            (rc && ((event.flags & EV_ERROR) || (event.fflags & (NOTE_DELETE | NOTE_RENAME | NOTE_REVOKE)))))
            return diagnostic("watchFailed");
        Snapshot now;
        Cells changes;
        if (!inventory(dir, now) || !compare(before, now, changes))
            return outcome("overflow");
        if (!changes.empty())
            return tag("events", boxed(changes));
        if (rc)
            return outcome("overflow");
        if (!left || Clock::now() >= end)
            return outcome("timeout");
    }
}
#else
V observe(int dir, Clock::time_point end) {
    Descriptor watcher(inotify_init1(IN_NONBLOCK | IN_CLOEXEC));
    auto path = "/proc/self/fd/" + std::to_string(dir);
    constexpr uint32_t mask =
        IN_CREATE | IN_DELETE | IN_MODIFY | IN_ATTRIB | IN_MOVE | IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR;
    if (!watcher || inotify_add_watch(watcher.fd, path.c_str(), mask) < 0)
        return diagnostic("watchFailed");
    alignas(inotify_event) std::array<char, 32768> buffer{};
    for (;;) {
        context.poll();
        pollfd p{watcher.fd, POLLIN, 0};
        auto left = remaining(end);
        int ready = poll(&p, 1, left);
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready < 0 || (p.revents & (POLLERR | POLLNVAL | POLLHUP)))
            return diagnostic("watchFailed");
        if (!ready) {
            if (!left || Clock::now() >= end)
                return outcome("timeout");
            continue;
        }
        auto n = read(watcher.fd, buffer.data(), buffer.size());
        if (n < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (n <= 0)
            return diagnostic("watchFailed");
        Cells changes;
        for (size_t at = 0; at < static_cast<size_t>(n);) {
            auto& e = *reinterpret_cast<const inotify_event*>(buffer.data() + at);
            if (!e.len ||
                (e.mask & (IN_Q_OVERFLOW | IN_IGNORED | IN_UNMOUNT | IN_MOVE_SELF | IN_DELETE_SELF)))
                return outcome("overflow");
            unsigned action = e.mask & IN_CREATE       ? 1
                              : e.mask & IN_DELETE     ? 2
                              : e.mask & IN_MOVED_FROM ? 4
                              : e.mask & IN_MOVED_TO   ? 5
                                                       : 3;
            if (!collect(changes, e.name, action))
                return outcome("overflow");
            at += sizeof(e) + e.len;
        }
        if (!changes.empty())
            return tag("events", boxed(changes));
    }
}
#endif
} // namespace
HAP_STD(input,Watch) {
    auto root = handle<Root>(a);
    Location path(*root, field(b, "path"));
    if (!root->read || !root->selected.empty() || !path.parent)
        return diagnostic("watchFailed");
    auto dir = path.open(O_RDONLY | O_DIRECTORY);
    if (!dir)
        return diagnostic("watchFailed");
    auto timeout = count(field(b, "timeoutMs"));
    if (timeout > 3600000)
        return outcome("range");
    return observe(dir.fd, Clock::now() + milliseconds(timeout));
}
} // namespace hap::rt::lib
