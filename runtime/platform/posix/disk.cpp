#include "platform/posix/root.hpp"
#include "standard/data/providers.hpp"
#include <array>
#include <limits>
#include <mutex>

namespace hap::rt::lib {
using namespace rooted;
namespace {
struct Disk final : Opaque {
    Descriptor file;
    std::mutex access;
    size_t limit = 0, mapped = 0;
    bool writable = false, append = false;
};

bool zero_range(int fd, off_t start, off_t length) {
    // Deallocate full blocks when the backing file system supports it.
    // A regular zero write has the same byte semantics on other volumes.
#ifdef __APPLE__
    fpunchhole_t hole{};
    hole.fp_offset = start;
    hole.fp_length = length;
    if (!fcntl(fd, F_PUNCHHOLE, &hole))
        return true;
#else
    if (!fallocate(fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, start, length))
        return true;
#endif
    if (errno != EINVAL && errno != EOPNOTSUPP && errno != ENOSYS)
        return false;
    static constexpr std::array<char, 16384> zero{};
    while (length > 0) {
        auto n = pwrite(fd, zero.data(), std::min<size_t>(zero.size(), static_cast<size_t>(length)), start);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        start += n;
        length -= n;
    }
    return true;
}
} // namespace

HAP_STD(disk,Open) {
    auto root = handle<Root>(a);
    Location path(*root, field(b, "path"));
    bool write = truth(field(b, "write"));
    auto mode = string(field(b, "mode"));
    if (!root->read || !path || (write && !root->manage) ||
        (!write && (mode == "append" || mode == "create")))
        return diagnostic("openFailed");
    auto d = std::make_shared<Disk>();
    d->writable = write;
    d->append = mode == "append";
    d->limit = root->max_bytes;
    int flags = write ? O_RDWR : O_RDONLY;
    if (d->append)
        flags |= O_APPEND;
    if (mode != "create")
        d->file = path.regular(flags);
#ifdef __APPLE__
    if (mode == "create")
        flags |= O_EXLOCK | O_NONBLOCK;
#endif
    if (!d->file && (mode == "create" || d->append))
        d->file = path.open(flags | O_EXCL | O_CREAT, 0600);
    struct stat attr{};
    if (!d->file || fstat(d->file.fd, &attr) || !S_ISREG(attr.st_mode) || (write && attr.st_nlink != 1))
        return diagnostic("openFailed");
    if (mode == "create" && flock(d->file.fd, LOCK_EX | LOCK_NB))
        return diagnostic("openFailed");
    if (mode == "map") {
        if (attr.st_size <= 0 || static_cast<uint64_t>(attr.st_size) > d->limit)
            return outcome("range");
        // The Hapanta view always copies bytes. Use positional I/O against the
        // page cache so external truncation produces a fault outcome, not SIGBUS.
        d->mapped = static_cast<size_t>(attr.st_size);
    }
    if (mode == "lock") {
        auto offset = count(field(b, "offset")), length = count(field(b, "length"));
        constexpr auto max = static_cast<uint64_t>(std::numeric_limits<off_t>::max());
        if (!length || offset > max || length > max - offset)
            return outcome("range");
        struct flock lock{};
        lock.l_type = write ? F_WRLCK : F_RDLCK;
        lock.l_whence = SEEK_SET;
        lock.l_start = static_cast<off_t>(offset);
        lock.l_len = static_cast<off_t>(length);
        // Ownership follows this open description, even with multiple
        // callbacks on one inode in a single process.
        if (fcntl(d->file.fd, F_OFD_SETLK, &lock))
            return errno == EAGAIN || errno == EACCES ? outcome("busy") : diagnostic("lockFailed");
    }
    return tag("opened", resource(d));
}

HAP_STD(disk,Access) {
    auto d = handle<Disk>(a);
    std::lock_guard guard(d->access);
    if (!d->file)
        return outcome("closed");
    auto fd = d->file.fd;
    auto op = string(field(b, "op"));
    struct stat attr{};
    if (fstat(fd, &attr) || attr.st_size < 0)
        return diagnostic("readFailed");
    size_t length = static_cast<size_t>(attr.st_size);
    bool writable = d->writable && attr.st_nlink == 1;
    if (op == "size")
        return tag("size", natural(length));
    if (op == "flush")
        return writable && !fsync(fd) ? outcome("flushed") : diagnostic("flushFailed");
    if (op == "sparse" || op == "zero") {
        if (!writable)
            return outcome("readOnly");
        // POSIX files support creating holes without a separate mode bit.
        if (op == "sparse")
            return outcome("sparse");
        auto at = count(field(b, "offset")), n = count(field(b, "length"));
        auto limit = std::min(d->limit, length);
        if (!n || at > limit || n > limit - at)
            return outcome("range");
        return zero_range(fd, static_cast<off_t>(at), static_cast<off_t>(n)) ? outcome("zeroed")
                                                                             : diagnostic("zeroFailed");
    }
    size_t at = 0;
    if (has(b, "offset")) {
        at = count(field(b, "offset"));
        if (at > d->limit)
            return outcome("range");
        if (!d->mapped && lseek(fd, static_cast<off_t>(at), SEEK_SET) < 0)
            return diagnostic("seekFailed");
    } else {
        auto current = lseek(fd, 0, d->append && op != "position" ? SEEK_END : SEEK_CUR);
        if (current < 0)
            return diagnostic("seekFailed");
        at = static_cast<size_t>(current);
    }
    if (op == "position" || op == "seek")
        return tag("position", natural(at));
    auto limit = d->mapped ? std::min(d->mapped, length) : d->limit;
    if (at > limit)
        return outcome("range");
    if (op == "truncate")
        return writable && !ftruncate(fd, static_cast<off_t>(at)) ? outcome("truncated")
                                                                  : diagnostic("truncateFailed");
    if (op == "read") {
        size_t countBytes = count(field(b, "count"));
        if (countBytes > limit - at)
            return outcome("range");
        Bytes data(countBytes);
        size_t done = 0;
        while (done < countBytes) {
            auto n = d->mapped
                         ? pread(fd, data.data() + done, countBytes - done, static_cast<off_t>(at + done))
                         : read(fd, data.data() + done, countBytes - done);
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0 || (!n && d->mapped))
                return diagnostic("readFailed");
            if (!n)
                break;
            done += static_cast<size_t>(n);
        }
        data.resize(done);
        return tag("bytes", stored(Kind::u8, std::move(data), vector_shape(done)));
    }
    if (op != "write" || !writable)
        return diagnostic("writeFailed");
    auto data = field(b, "bytes");
    auto view = octet_view(data);
    if (view.size() > limit - at)
        return outcome("range");
    size_t done = 0;
    while (done < view.size()) {
        auto n = d->mapped ? pwrite(fd, view.data() + done, view.size() - done, static_cast<off_t>(at + done))
                           : write(fd, view.data() + done, view.size() - done);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return tag("writeFailed", natural(done));
        done += static_cast<size_t>(n);
    }
    return tag("written", natural(done));
}
HAP_STD(disk,Close) {
    auto d = handle<Disk>(b);
    std::lock_guard guard(d->access);
    return d->file.close() ? outcome("closed") : diagnostic("closeFailed");
}
} // namespace hap::rt::lib
