#include "platform/posix/ipc.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib {
namespace {
struct Channel final : Opaque {
    local::Registration name;
    posix::Descriptor object;
    void* view = MAP_FAILED;
    size_t length = 0;
    bool queue = false, connected = false;
    bool close() {
        bool ok = true;
        if (view != MAP_FAILED)
            ok = !munmap(std::exchange(view, MAP_FAILED), length);
        ok &= object.close();
        return name.close() && ok;
    }
    ~Channel() {
        close();
    }
    const char* mapping(const V& options) {
        length = count(field(options, "size"));
        if (!length || length > (16u << 20))
            return "range";
        bool create = truth(field(options, "create"));
        int mode = O_RDWR | (create ? O_CREAT | O_EXCL : 0);
#ifndef __APPLE__
        mode |= O_CLOEXEC;
#endif
        posix::Descriptor region(shm_open(name.region.c_str(), mode, 0600));
        if (!region || fcntl(region.fd, F_SETFD, FD_CLOEXEC) < 0)
            return "unavailable";
        if (create) {
            if (ftruncate(region.fd, static_cast<off_t>(length)))
                return "unavailable";
#ifndef __APPLE__
            if (posix_fallocate(region.fd, 0, static_cast<off_t>(length)))
                return "unavailable";
#endif
        }
        struct stat st{};
        if (fstat(region.fd, &st) || st.st_uid != geteuid())
            return "unavailable";
        if (st.st_size < static_cast<off_t>(length))
            return "range";
        view = mmap(nullptr, length, PROT_READ | PROT_WRITE, MAP_SHARED, region.fd, 0);
        return view != MAP_FAILED ? nullptr : "unavailable";
    }
    const char* permit(const V& options, bool first) {
        auto limit = count(field(options, "permits"));
        if (!limit || limit > 65536)
            return "range";
        int fd = name.state.fd;
        if (first) {
            if (ftruncate(fd, static_cast<off_t>(limit)))
                return "unavailable";
        } else {
            struct stat st{};
            if (fstat(fd, &st) || st.st_size < 1 || st.st_size > 65536)
                return "unavailable";
            limit = static_cast<size_t>(st.st_size);
        }
        // One byte-range lock per permit. The kernel returns the permit
        // on close, including when a process exits without unwinding.
        for (size_t slot = 1; slot <= limit; ++slot) {
            auto result = local::lock(fd, static_cast<off_t>(slot), F_WRLCK);
            if (result == local::Lock::granted)
                return nullptr;
            if (result == local::Lock::failed)
                return "unavailable";
        }
        return "busy";
    }
};
} // namespace
HAP_STD(channel,Open){
    auto ep = handle<LocalEndpoint>(a);
    if (string(field(b, "kind")) != ep->kind)
        return outcome("denied");
    auto ch = std::make_shared<Channel>();
    local::DirectoryLock guard;
    if (!guard.acquire())
        return outcome("unavailable");
    bool create = ep->kind == "queue" || ep->kind == "semaphore" ||
                  truth(field(b, ep->kind == "pipe" ? "server" : "create"));
    auto state = ch->name.lookup(*ep, create);
    bool first = state == local::Lock::granted;
    if (state == local::Lock::failed || (first && !create))
        return outcome("unavailable");
    if (ep->kind == "semaphore") {
        if (auto error = ch->permit(b, first))
            return outcome(error);
    } else if (ep->kind == "shared") {
        if (create && !first)
            return outcome("exists");
        if (auto error = ch->mapping(b))
            return outcome(error);
    } else {
        if (create && !first)
            return outcome("unavailable");
        ch->queue = ep->kind == "queue";
        ch->object = local::endpoint(ch->name.address, create, ch->queue);
        if (!ch->object)
            return outcome("unavailable");
        ch->connected = !create;
    }
    return tag("opened", resource(ch));
}
HAP_STD(channel,Transfer){
    auto ch = handle<Channel>(a);
    if (has(b, "accept")) {
        if (ch->connected)
            return outcome("connected");
        posix::Descriptor peer(accept(ch->object.fd, nullptr, nullptr));
        if (!peer && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
            return outcome("pending");
        if (!local::configure(peer.fd))
            return outcome("unavailable");
        ch->object = std::move(peer);
        ch->connected = true;
        return outcome("connected");
    }
    const bool sending = has(b, "bytes");
    const auto source = sending ? field(b, "bytes") : V{};
    const auto bytes = sending ? octet_view(source) : std::string_view{};
    size_t n = sending ? bytes.size() : count(field(b, "count"));
    if (n > (1u << 20))
        return outcome("range");
    Bytes data(sending ? 0 : n);
    if (ch->view != MAP_FAILED) {
        auto offset = count(field(b, "offset"));
        if (offset > ch->length || n > ch->length - offset)
            return outcome("range");
        auto addr = static_cast<char*>(ch->view) + offset;
        if (sending) {
            if (n)
                std::memcpy(addr, bytes.data(), n);
            return tag("written", natural(n));
        }
        if (n)
            std::memcpy(data.data(), addr, n);
    } else {
        if (!ch->queue && !ch->connected)
            return outcome("pending");
        ssize_t got;
        do
            got = sending ? send(ch->object.fd, bytes.data(), n, 0) : recv(ch->object.fd, data.data(), n, 0);
        while (got < 0 && errno == EINTR);
        if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return outcome("pending");
        if (got < 0 || (!got && !sending && !ch->queue))
            return outcome("closed");
        if (sending)
            return tag("written", natural(got));
        data.resize(got);
    }
    auto shape = vector_shape(data.size());
    return tag("bytes", stored(Kind::u8, std::move(data), std::move(shape)));
}
HAP_STD(channel,Send){
    auto ep = handle<LocalEndpoint>(a);
    if (ep->kind != "queue")
        return outcome("denied");
    auto bytes = octet_view(b);
    if (bytes.empty() || bytes.size() > 424)
        return outcome("range");
    local::Registration queue;
    local::DirectoryLock guard;
    if (!guard.acquire() || queue.lookup(*ep, false) != local::Lock::held)
        return outcome("unavailable");
    auto channel = local::endpoint(queue.address, false, true);
    if (!channel || send(channel.fd, bytes.data(), bytes.size(), 0) != static_cast<ssize_t>(bytes.size()))
        return outcome("unavailable");
    return tag("sent", natural(bytes.size()));
}
HAP_STD(channel,Close){
    return handle<Channel>(b)->close() ? outcome("closed") : tag("closeFailed", text("unavailable"));
}
} // namespace hap::rt::lib
