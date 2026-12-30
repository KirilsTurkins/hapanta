#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#include "standard/desktop/windows.hpp"

namespace hap::rt::lib {
namespace {
struct SerialPort final : Opaque { std::wstring path; };
struct SerialSession final : Opaque {
    NativeHandle file;
    DCB saved{};
    COMMTIMEOUTS timeouts{};
    bool changed = false;
    bool close() {
        bool ok = true;
        if (std::exchange(changed, false)) {
            ok = SetCommTimeouts(file.value, &timeouts) != 0;
            ok &= SetCommState(file.value, &saved) != 0;
        }
        return file.close() && ok;
    }
    ~SerialSession() { close(); }
};
} // namespace
HAP_GRANT(serial) {
    require(value.starts_with("COM") && value.size() >= 4 && value.size() <= 7 && value[3] != '0' &&
            value.find_first_not_of("0123456789", 3) == value.npos, "expected serial=COM<number>");
    auto port = std::make_shared<SerialPort>();
    port->path = L"\\\\.\\" + wide(value);
    return resource(port);
}
HAP_STD(serial,Open) {
    auto port = handle<SerialPort>(a);
    auto session = std::make_shared<SerialSession>();
    session->file = NativeHandle(CreateFileW(port->path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    HANDLE h = session->file.value;
    session->saved.DCBlength = sizeof(DCB);
    if (!session->file || !GetCommState(h, &session->saved) || !GetCommTimeouts(h, &session->timeouts))
        return outcome("unavailable");
    DCB d{};
    d.DCBlength = sizeof(d);
    d.fBinary = TRUE;
    d.BaudRate = static_cast<DWORD>(count(field(b, "baud")));
    d.ByteSize = static_cast<BYTE>(count(field(b, "bits")));
    d.Parity = static_cast<BYTE>(count(field(b, "parity")));
    d.fParity = d.Parity != NOPARITY;
    d.StopBits = truth(field(b, "two")) ? TWOSTOPBITS : ONESTOPBIT;
    auto ms = static_cast<DWORD>(count(field(b, "timeoutMs")));
    COMMTIMEOUTS timeout{MAXDWORD, MAXDWORD, ms, 0, ms};
    session->changed = true;
    if (!SetCommState(h, &d) || !SetCommTimeouts(h, &timeout))
        return outcome("unavailable");
    return tag("opened", resource(session));
}
HAP_STD(serial,Transfer) {
    auto s = handle<SerialSession>(a);
    DWORD n{};
    if (has(b, "bytes")) {
        const V value = field(b, "bytes");
        auto data = octet_view(value);
        if (data.size() > 65536)
            return outcome("range");
        return WriteFile(s->file.value, data.data(), static_cast<DWORD>(data.size()), &n, nullptr)
                   ? tag("written", natural(n)) : outcome("writeFailed");
    }
    auto size = count(field(b, "count"));
    if (size > 65536)
        return outcome("range");
    Bytes data(size);
    if (!ReadFile(s->file.value, data.data(), static_cast<DWORD>(size), &n, nullptr))
        return outcome("readFailed");
    if (!n)
        return outcome("timeout");
    data.resize(n);
    return tag("bytes", stored(Kind::u8, std::move(data), vector_shape(n)));
}
HAP_STD(serial,Close) {
    return handle<SerialSession>(b)->close() ? outcome("closed") : tag("closeFailed", text("unavailable"));
}
} // namespace hap::rt::lib
