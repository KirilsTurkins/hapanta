#include "standard/data/providers.hpp"
#include "standard/data/scope.hpp"
#include "standard/system/ipc.hpp"
#include "standard/system/view.hpp"

namespace hap::rt::lib {
namespace {
struct Channel final : Opaque {
    NativeHandle object;
    void* view = nullptr;
    size_t length = 0;
    bool permit = false;
    bool close() {
        bool ok = true;
        if (view)
            ok = UnmapViewOfFile(std::exchange(view, nullptr)) != 0;
        if (std::exchange(permit, false))
            ok &= ReleaseSemaphore(object.value, 1, nullptr) != 0;
        return object.close() && ok;
    }
    ~Channel() {
        close();
    }
};
std::wstring channel_name(const LocalEndpoint& endpoint) {
    return (endpoint.kind == "pipe"    ? L"\\\\.\\pipe\\"
            : endpoint.kind == "queue" ? L"\\\\.\\mailslot\\"
                                       : L"Local\\") +
           wide(endpoint.name);
}
} // namespace
HAP_STD(channel,Open) {
    auto ep = handle<LocalEndpoint>(a);
    if (string(field(b, "kind")) != ep->kind)
        return outcome("denied");
    auto ch = std::make_shared<Channel>();
    auto path = channel_name(*ep);
    auto name = path.c_str();
    if (ep->kind == "pipe") {
        if (truth(field(b, "server"))) {
            ch->object = NativeHandle(CreateNamedPipeW(
                name, PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
                PIPE_TYPE_BYTE | PIPE_NOWAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 65536, 65536, 0, nullptr));
        } else {
            ch->object =
                NativeHandle(CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                         SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr));
            DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
            if (ch->object && !SetNamedPipeHandleState(ch->object.value, &mode, nullptr, nullptr))
                return outcome("unavailable");
        }
    } else if (ep->kind == "queue") {
        ch->object = NativeHandle(CreateMailslotW(name, 424, 0, nullptr));
    } else if (ep->kind == "shared") {
        ch->length = count(field(b, "size"));
        if (!ch->length || ch->length > (16u << 20))
            return outcome("range");
        bool create = truth(field(b, "create"));
        if (create) {
            ch->object = NativeHandle(CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                                         static_cast<DWORD>(ch->length), name));
            if (ch->object && GetLastError() == ERROR_ALREADY_EXISTS)
                return outcome("exists");
        } else
            ch->object = NativeHandle(OpenFileMappingW(FILE_MAP_WRITE, FALSE, name));
        if (ch->object) {
            ch->view = MapViewOfFile(ch->object.value, FILE_MAP_WRITE, 0, 0, ch->length);
            if (!ch->view)
                return outcome("range");
        }
    } else {
        auto n = count(field(b, "permits"));
        if (!n || n > 65536)
            return outcome("range");
        ch->object =
            NativeHandle(CreateSemaphoreW(nullptr, static_cast<LONG>(n), static_cast<LONG>(n), name));
        if (ch->object) {
            auto result = WaitForSingleObject(ch->object.value, 0);
            if (result != WAIT_OBJECT_0)
                return outcome(result == WAIT_TIMEOUT ? "busy" : "unavailable");
            ch->permit = true;
        }
    }
    return ch->object ? tag("opened", resource(ch)) : outcome("unavailable");
}
HAP_STD(channel,Transfer) {
    auto ch = handle<Channel>(a);
    DWORD done{};
    if (has(b, "accept")) {
        // In PIPE_NOWAIT mode a successful first call can mean "listening".
        if (ConnectNamedPipe(ch->object.value, nullptr))
            return outcome("pending");
        const auto error = GetLastError();
        if (error == ERROR_PIPE_CONNECTED)
            return outcome("connected");
        return outcome(error == ERROR_PIPE_LISTENING ? "pending" : "unavailable");
    }
    // A write borrows the operand only during the synchronous OS call.
    // Allocate reads in their final byte vector, including mapped reads.
    const bool write = has(b, "bytes");
    const auto source = write ? field(b, "bytes") : V{};
    const auto span = write ? octet_view(source) : std::string_view{};
    const auto n = write ? span.size() : count(field(b, "count"));
    if (n > (1u << 20))
        return outcome("range");
    Bytes data(write ? 0 : n);
    if (ch->view) {
        const auto offset = count(field(b, "offset"));
        if (offset > ch->length || n > ch->length - offset)
            return outcome("range");
        auto address = static_cast<char*>(ch->view) + offset;
        if (n && !(write ? copy_view(address, span.data(), n) : copy_view(data.data(), address, n)))
            return outcome("unavailable");
        if (write)
            return tag("written", natural(n));
    } else if (write) {
        if (!WriteFile(ch->object.value, span.data(), static_cast<DWORD>(n), &done, nullptr))
            return outcome("closed");
        return tag("written", natural(done));
    } else {
        if (!ReadFile(ch->object.value, data.data(), static_cast<DWORD>(n), &done, nullptr)) {
            auto error = GetLastError();
            if (error == ERROR_SEM_TIMEOUT || error == ERROR_NO_DATA)
                return outcome("pending");
            return outcome(error == ERROR_BROKEN_PIPE ? "closed" : "unavailable");
        }
        data.resize(done);
    }
    auto shape = vector_shape(data.size());
    return tag("bytes", stored(Kind::u8, std::move(data), std::move(shape)));
}
HAP_STD(channel,Send) {
    auto ep = handle<LocalEndpoint>(a);
    if (ep->kind != "queue")
        return outcome("denied");
    auto data = octet_view(b);
    if (data.empty() || data.size() > 424)
        return outcome("range");
    NativeHandle destination(CreateFileW(channel_name(*ep).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                         OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr));
    DWORD n{};
    return destination &&
                   WriteFile(destination.value, data.data(), static_cast<DWORD>(data.size()), &n, nullptr) &&
                   n == data.size()
               ? tag("sent", natural(n))
               : outcome("unavailable");
}
HAP_STD(channel,Close) {
    return handle<Channel>(b)->close() ? outcome("closed") : tag("closeFailed", text("unavailable"));
}
} // namespace hap::rt::lib
