#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "third_party/msquic/msquic.h"
#include "standard/network/network.hpp"

#include <shlobj.h>
#include <wintrust.h>
#include <softpub.h>
#include <condition_variable>
#pragma comment(lib, "wintrust.lib")
#include <filesystem>
#include <array>
#include <charconv>
#include <bit>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace hap::rt::lib::net {
namespace {
using namespace std::chrono;
void check(QUIC_STATUS status) {
    if (QUIC_FAILED(status))
        throw Error();
}

// The runtime pack uses Authenticode. Its signing level need not match
// the kernel image-integrity policy used for a system component.
bool signed_runtime(const std::filesystem::path& path) {
    WINTRUST_FILE_INFO file{};
    file.cbStruct = sizeof(file);
    file.pcwszFilePath = path.c_str();
    WINTRUST_DATA data{};
    data.cbStruct = sizeof(data);
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &file;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    GUID policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    auto status = WinVerifyTrust(nullptr, &policy, &data);
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &policy, &data);
    return status == ERROR_SUCCESS;
}

// Prefer an application deployment or Windows component. A machine-wide
// .NET installation also ships the signed v2 Windows library. Only examine
// stable version folders under the system Program Files known folder.
// Never search PATH, a user-supplied DLL path or the working directory.
HMODULE load_quic() {
    constexpr DWORD flags = LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_REQUIRE_SIGNED_TARGET;
    if (auto local = LoadLibraryExW(L"msquic.dll", nullptr, flags | LOAD_LIBRARY_SEARCH_APPLICATION_DIR))
        return local;
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles, KF_FLAG_DEFAULT, nullptr, &folder)))
        return nullptr;
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> guard(folder, CoTaskMemFree);
    namespace fs = std::filesystem;
    auto root = fs::path(folder) / L"dotnet" / L"shared" / L"Microsoft.NETCore.App";
    std::error_code ec;
    std::map<std::array<unsigned, 3>, fs::path, std::greater<>> candidates;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        auto word = it->path().filename().u8string();
        std::string_view version(reinterpret_cast<const char*>(word.data()), word.size());
        std::array<unsigned, 3> parts{};
        bool valid = true;
        for (auto& part : parts) {
            auto stop = version.data() + version.size();
            auto [p, error] = std::from_chars(version.data(), stop, part);
            if (error != std::errc{} || (&part == &parts.back() ? p != stop : (p == stop || *p != '.'))) {
                valid = false;
                break;
            }
            if (p != stop)
                version.remove_prefix(p + 1 - version.data());
        }
        if (valid && parts[0] >= 7)
            candidates.emplace(parts, it->path() / L"msquic.dll");
    }
    for (const auto& entry : candidates) {
        if (!signed_runtime(entry.second))
            continue;
        if (auto module = LoadLibraryExW(entry.second.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
            return module;
    }
    return nullptr;
}

// One exchange uses one bidirectional stream. MsQuic owns the TLS handshake,
// packet protection, congestion control, loss recovery and stream reassembly.
// No callback crosses into Hapanta on a transport worker thread.
struct Exchange {
    HMODULE module = nullptr;
    const QUIC_API_TABLE* api = nullptr;
    MsQuicCloseFn close = nullptr;
    HQUIC registration = nullptr, configuration = nullptr, connection = nullptr, stream = nullptr;
    std::mutex guard;
    std::condition_variable changed;
    std::string response;
    const char* failure = nullptr;
    PeerVerifier verify;
    bool verified = false;
    bool connected = false, complete = false;
    size_t limit;
    QUIC_BUFFER send{};

    explicit Exchange(size_t bound) : limit(bound) {}
    ~Exchange() {
        // Closing outside a callback drains all callbacks using this context.
        if (connection)
            api->ConnectionShutdown(connection, QUIC_CONNECTION_SHUTDOWN_FLAG_NONE, 0);
        if (stream)
            api->StreamClose(stream);
        if (connection)
            api->ConnectionClose(connection);
        if (configuration)
            api->ConfigurationClose(configuration);
        if (registration)
            api->RegistrationClose(registration);
        if (api)
            close(api);
        if (module)
            FreeLibrary(module);
    }
    static QUIC_STATUS QUIC_API on_connection(HQUIC, void* state, QUIC_CONNECTION_EVENT* e) {
        auto& self = *static_cast<Exchange*>(state);
        std::lock_guard lock(self.guard);
        if (e->Type == QUIC_CONNECTION_EVENT_PEER_CERTIFICATE_RECEIVED && self.verify) {
            try {
                self.verify(e->PEER_CERTIFICATE_RECEIVED.Certificate);
                self.verified = true;
            } catch (...) {
                self.failure = "certificateRejected";
                self.changed.notify_one();
                return QUIC_STATUS_ABORTED;
            }
        } else if (e->Type == QUIC_CONNECTION_EVENT_CONNECTED) {
            if (self.verify && !self.verified)
                self.failure = "certificateRejected";
            else
                self.connected = true;
        } else if (e->Type == QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_TRANSPORT ||
                   e->Type == QUIC_CONNECTION_EVENT_SHUTDOWN_INITIATED_BY_PEER ||
                   e->Type == QUIC_CONNECTION_EVENT_SHUTDOWN_COMPLETE) {
            if (!self.complete && !self.failure)
                self.failure = "unavailable";
        }
        self.changed.notify_one();
        return QUIC_STATUS_SUCCESS;
    }
    static QUIC_STATUS QUIC_API on_stream(HQUIC, void* state, QUIC_STREAM_EVENT* e) {
        auto& self = *static_cast<Exchange*>(state);
        std::lock_guard lock(self.guard);
        if (e->Type == QUIC_STREAM_EVENT_RECEIVE && !self.failure) {
            if (e->RECEIVE.TotalBufferLength > self.limit - self.response.size())
                self.failure = "limit";
            else {
                try {
                    for (uint32_t i = 0; i < e->RECEIVE.BufferCount; ++i) {
                        auto b = e->RECEIVE.Buffers[i];
                        self.response.append(reinterpret_cast<const char*>(b.Buffer), b.Length);
                    }
                } catch (...) {
                    self.failure = "unavailable";
                }
            }
        } else if (e->Type == QUIC_STREAM_EVENT_PEER_SEND_SHUTDOWN)
            self.complete = true;
        else if ((e->Type == QUIC_STREAM_EVENT_START_COMPLETE && QUIC_FAILED(e->START_COMPLETE.Status)) ||
                 e->Type == QUIC_STREAM_EVENT_PEER_SEND_ABORTED ||
                 e->Type == QUIC_STREAM_EVENT_PEER_RECEIVE_ABORTED ||
                 (e->Type == QUIC_STREAM_EVENT_SHUTDOWN_COMPLETE && !self.complete)) {
            if (!self.failure)
                self.failure = "streamFailed";
        }
        self.changed.notify_one();
        return QUIC_STATUS_SUCCESS;
    }
    void wait(const bool& done) {
        std::unique_lock lock(guard);
        while (!done && !failure) {
            context.poll();
            changed.wait_for(lock, milliseconds(10));
        }
        if (failure)
            throw Error(failure);
    }
    void open(const Endpoint& peer, std::string alpn) {
        module = load_quic();
        if (!module)
            throw Error("unsupported");
        auto start = std::bit_cast<MsQuicOpenVersionFn>(GetProcAddress(module, "MsQuicOpenVersion"));
        close = std::bit_cast<MsQuicCloseFn>(GetProcAddress(module, "MsQuicClose"));
        if (!start || !close)
            throw Error("unsupported");
        const void* table = nullptr;
        check(start(QUIC_API_VERSION_2, &table));
        api = static_cast<const QUIC_API_TABLE*>(table);
        check(api->RegistrationOpen(nullptr, &registration));
        QUIC_BUFFER protocol{static_cast<uint32_t>(alpn.size()), reinterpret_cast<uint8_t*>(alpn.data())};
        check(api->ConfigurationOpen(registration, &protocol, 1, nullptr, 0, nullptr, &configuration));
        QUIC_CREDENTIAL_CONFIG credentials{};
        credentials.Type = QUIC_CREDENTIAL_TYPE_NONE;
        credentials.Flags = QUIC_CREDENTIAL_FLAG_CLIENT;
        if (verify)
            credentials.Flags |= QUIC_CREDENTIAL_FLAG_INDICATE_CERTIFICATE_RECEIVED |
                                 QUIC_CREDENTIAL_FLAG_DEFER_CERTIFICATE_VALIDATION;
        check(api->ConfigurationLoadCredential(configuration, &credentials));
        check(api->ConnectionOpen(registration, on_connection, this, &connection));
        check(api->ConnectionStart(connection, configuration, QUIC_ADDRESS_FAMILY_UNSPEC, peer.host.c_str(),
                                   peer.port));
        wait(connected);
    }
    V run(std::string_view data) {
        check(api->StreamOpen(connection, QUIC_STREAM_OPEN_FLAG_NONE, on_stream, this, &stream));
        send = {static_cast<uint32_t>(data.size()),
                reinterpret_cast<uint8_t*>(const_cast<char*>(data.data()))};
        check(api->StreamSend(stream, &send, 1, QUIC_SEND_FLAG_START | QUIC_SEND_FLAG_FIN, nullptr));
        wait(complete);
        std::lock_guard lock(guard);
        return tag("bytes", bytes(response));
    }
};
} // namespace
V quic_exchange(const Endpoint& peer, const std::string& alpn, std::string_view data, size_t limit,
                const PeerVerifier& verify) {
    Exchange exchange(limit);
    exchange.verify = verify;
    exchange.open(peer, alpn);
    return exchange.run(data);
}
} // namespace hap::rt::lib::net
