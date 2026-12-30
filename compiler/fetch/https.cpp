#include "fetch/github.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <array>
#include <system_error>

namespace hap::fetch {
namespace {
void require(bool ok, const char* message) {
    if (!ok)
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), message);
}
struct Handle {
    HINTERNET value;
    explicit Handle(HINTERNET handle) : value(handle) {
        require(handle != nullptr, "cannot open GitHub HTTPS request");
    }
    ~Handle() {
        WinHttpCloseHandle(value);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
std::string location(HINTERNET request) {
    std::array<wchar_t, 16385> target{};
    DWORD size = sizeof(target);
    require(WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, nullptr, target.data(), &size, nullptr),
            "missing GitHub asset redirect");
    std::string result;
    for (DWORD i = 0; i < size / sizeof(wchar_t); ++i) {
        if (target[i] < 33 || target[i] >= 127)
            throw std::invalid_argument("invalid release redirect");
        result.push_back(static_cast<char>(target[i]));
    }
    return result;
}

void authorize(HINTERNET request) {
    // Read only the explicit fetch credential, directly into a temporary
    // header. No ambient GitHub CLI credentials and no token in argv.
    constexpr std::wstring_view prefix = L"Authorization: Bearer ";
    constexpr DWORD capacity = 4097;
    struct Header {
        std::array<wchar_t, prefix.size() + capacity + 2> data{};
        ~Header() {
            SecureZeroMemory(data.data(), sizeof(data));
        }
    } header;
    std::ranges::copy(prefix, header.data.begin());
    auto token = header.data.data() + prefix.size();
    const auto length = GetEnvironmentVariableW(L"HAPANTA_GITHUB_TOKEN", token, capacity);
    if (!length)
        throw std::invalid_argument("--github-auth requires HAPANTA_GITHUB_TOKEN in the fetch environment");
    if (length >= capacity || !std::ranges::all_of(std::wstring_view(token, length), [](wchar_t ch) {
            return (ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') || (ch >= L'0' && ch <= L'9') ||
                   std::wstring_view(L"-._~+/=").find(ch) != std::wstring_view::npos;
        }))
        throw std::invalid_argument("invalid HAPANTA_GITHUB_TOKEN");
    token[length] = L'\r';
    token[length + 1] = L'\n';
    require(WinHttpAddRequestHeaders(request, header.data.data(), DWORD(-1), WINHTTP_ADDREQ_FLAG_ADD),
            "cannot set GitHub authorization");
}
} // namespace

Response https(const Request& get) {
    const auto& [host, path, limit, resource_kind, authenticated] = get;
    if (authenticated && host != "api.github.com")
        throw std::invalid_argument("authorization is restricted to the GitHub API");
    // All endpoints and redirect targets have already passed the GitHub
    // adapter's ASCII and origin checks. Leave TLS validation to Windows.
    Handle session(WinHttpOpen(L"Hapanta/" HAPANTA_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
    require(WinHttpSetTimeouts(session.value, 10000, 15000, 30000, 30000), "cannot set HTTPS timeouts");
    const std::wstring name(host.begin(), host.end()), resource(path.begin(), path.end());
    Handle connection(WinHttpConnect(session.value, name.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
    Handle request(WinHttpOpenRequest(connection.value, L"GET", resource.c_str(), nullptr, nullptr, nullptr,
                                      WINHTTP_FLAG_SECURE | WINHTTP_FLAG_ESCAPE_DISABLE));
    DWORD disable = WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_REDIRECTS;
    require(WinHttpSetOption(request.value, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable)),
            "cannot enforce GitHub transport policy");
    if (authenticated)
        authorize(request.value);
    const auto headers = resource_kind == Resource::metadata
                             ? L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2026-03-10\r\n"
                         : host == "api.github.com"
                             ? L"Accept: application/octet-stream\r\nX-GitHub-Api-Version: 2026-03-10\r\n"
                             : L"Accept: application/octet-stream\r\n";
    require(WinHttpSendRequest(request.value, headers, DWORD(-1), nullptr, 0, 0, 0), "GitHub request failed");
    require(WinHttpReceiveResponse(request.value, nullptr), "cannot receive GitHub response");
    DWORD code = 0, size = sizeof(code);
    require(WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr,
                                &code, &size, nullptr),
            "missing GitHub response status");
    Response response{code, {}, {}};
    if (code >= 300 && code < 400)
        response.location = location(request.value);
    if (code != 200)
        return response;
    std::array<uint8_t, 32768> chunk{};
    const auto start = GetTickCount64();
    for (;;) {
        DWORD count = 0;
        require(WinHttpReadData(request.value, chunk.data(), static_cast<DWORD>(chunk.size()), &count),
                "cannot read GitHub response");
        if (!count)
            return response;
        if (count > limit - response.bytes.size())
            throw std::invalid_argument("GitHub response exceeds the expected size");
        if (GetTickCount64() - start > 120000)
            throw std::runtime_error("GitHub response timed out");
        response.bytes.insert(response.bytes.end(), chunk.data(), chunk.data() + count);
    }
}
} // namespace hap::fetch
