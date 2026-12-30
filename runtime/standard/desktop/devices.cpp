#include "standard/security/grant.hpp"
#include "standard/system/streams.hpp"
#include "standard/desktop/windows.hpp"

#include <array>
#include <iostream>

namespace hap::rt::lib {
namespace {
struct Device final : Borrow {
    std::mutex guard;
    HANDLE handle;
    explicit Device(DWORD slot) : handle(GetStdHandle(slot)) {
        require(handle && handle != INVALID_HANDLE_VALUE, "requested process stream unavailable");
    }
};
V input() {
    auto device = std::make_shared<Device>(STD_INPUT_HANDLE);
    return source(*device, [device](Site) -> SourceEvent {
        DWORD mode{}, got{};
        if (GetConsoleMode(device->handle, &mode)) {
            std::array<wchar_t, 4096> line{};
            if (!ReadConsoleW(device->handle, line.data(), static_cast<DWORD>(line.size()), &got, nullptr))
                return read_error(0, "read");
            if (!got || line.front() == 26)
                return outcome("end");
            return narrow(std::wstring_view(line.data(), got));
        }
        std::array<char, 16384> data{};
        if (!ReadFile(device->handle, data.data(), static_cast<DWORD>(data.size()), &got, nullptr)) {
            auto error = GetLastError();
            if (error == ERROR_HANDLE_EOF || error == ERROR_BROKEN_PIPE)
                return outcome("end");
            return read_error(0, "read");
        }
        if (!got)
            return outcome("end");
        return std::string(data.data(), got);
    });
}
V output(DWORD slot = STD_OUTPUT_HANDLE) {
    auto device = std::make_shared<Device>(slot);
    auto& stream = slot == STD_ERROR_HANDLE ? std::cerr : std::cout;
    return sink(
        *device,
        [device, &stream](std::string_view data, Site) -> WriteReply {
            std::lock_guard lock(device->guard);
            stream.flush();
            size_t count = 0;
            while (count != data.size()) {
                context.poll();
                auto n = static_cast<DWORD>(std::min<size_t>(data.size() - count, 65536));
                DWORD sent{};
                if (!WriteFile(device->handle, data.data() + count, n, &sent, nullptr) || !sent)
                    return write_error(count, "write");
                count += sent;
            }
            return count;
        },
        [device, &stream](Site) {
            std::lock_guard lock(device->guard);
            stream.flush();
            return outcome(stream ? "flushed" : "flushFailed");
        });
}
} // namespace
#undef stdout
#undef stdin
HAP_GRANT(stdout) {
    bare(value);
    return output();
}
HAP_GRANT(stdin) {
    bare(value);
    return input();
}
HAP_GRANT(sink) {
    if (value == "stderr")
        return output(STD_ERROR_HANDLE);
    bare(value);
    return output();
}
HAP_GRANT(source) {
    bare(value);
    return input();
}
} // namespace hap::rt::lib
