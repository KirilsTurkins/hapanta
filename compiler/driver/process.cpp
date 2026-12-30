#include "driver/process.hpp"
#include "syntax/source.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <stdexcept>
#include <system_error>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
std::wstring quote(std::wstring_view raw) {
    std::wstring s = L"\"";
    size_t escapes = 0;
    for (auto ch : raw) {
        if (ch == L'\\') {
            ++escapes;
            continue;
        }
        s.append(ch == L'"' ? 2 * escapes + 1 : escapes, L'\\');
        s.push_back(ch);
        escapes = 0;
    }
    s.append(2 * escapes, L'\\');
    return s + L'"';
}

struct Handle {
    HANDLE value{};
    void close() {
        if (value && value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
        value = nullptr;
    }
    ~Handle() {
        close();
    }
};

struct Redirect {
    Handle input, reader, writer;
    HANDLE inherit[2]{};
    std::vector<unsigned char> storage;
    LPPROC_THREAD_ATTRIBUTE_LIST attributes{};

    void prepare(STARTUPINFOEXW& startup) {
        SECURITY_ATTRIBUTES access{sizeof(access), nullptr, TRUE};
        input.value = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &access,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (input.value == INVALID_HANDLE_VALUE || !CreatePipe(&reader.value, &writer.value, &access, 0) ||
            !SetHandleInformation(reader.value, HANDLE_FLAG_INHERIT, 0))
            throw std::system_error(GetLastError(), std::system_category(), "create task pipe");
        // Restrict inheritance to this worker's two handles. Otherwise an
        // unrelated child could retain the writer and keep the reader alive.
        inherit[0] = input.value;
        inherit[1] = writer.value;
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        storage.resize(size);
        auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        if (!InitializeProcThreadAttributeList(list, 1, 0, &size))
            throw std::system_error(GetLastError(), std::system_category(), "initialize task handles");
        attributes = list;
        if (!UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof(inherit),
                                       nullptr, nullptr))
            throw std::system_error(GetLastError(), std::system_category(), "set task handles");
        startup.lpAttributeList = list;
        startup.StartupInfo.cb = sizeof(startup);
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = input.value;
        startup.StartupInfo.hStdOutput = startup.StartupInfo.hStdError = writer.value;
    }
    ~Redirect() {
        if (attributes)
            DeleteProcThreadAttributeList(attributes);
    }
};
} // namespace
int execute(const fs::path& path, const std::vector<std::wstring>& args, const wchar_t* cwd,
            std::string* transcript) {
    auto cmd = quote(path.native());
    for (const auto& arg : args)
        cmd += L" " + quote(arg);
    STARTUPINFOEXW start{};
    start.StartupInfo.cb = sizeof(STARTUPINFOW);
    Redirect redirect;
    if (transcript)
        redirect.prepare(start);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(path.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                        transcript ? EXTENDED_STARTUPINFO_PRESENT : 0, nullptr, cwd, &start.StartupInfo,
                        &process))
        throw std::runtime_error("cannot launch " + utf8(path) + ", system error " +
                                 std::to_string(GetLastError()));
    CloseHandle(process.hThread);
    DWORD pipe_error = ERROR_SUCCESS;
    if (transcript) {
        redirect.writer.close();
        char buffer[8192];
        DWORD got;
        while (ReadFile(redirect.reader.value, buffer, sizeof(buffer), &got, nullptr)) {
            if (got)
                capture(*transcript, buffer, got);
        }
        pipe_error = GetLastError();
        redirect.reader.close();
    }
    DWORD code = 1;
    const bool success = WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
                         GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    if (!success)
        throw std::runtime_error("waiting for " + utf8(path) + " failed");
    if (pipe_error != ERROR_SUCCESS && pipe_error != ERROR_BROKEN_PIPE)
        throw std::system_error(pipe_error, std::system_category(), "read task output");
    return static_cast<int>(code);
}

fs::path compiler_image() {
    std::wstring path(32768, 0);
    const auto len = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!len || len == path.size())
        throw std::runtime_error("cannot find the compiler directory");
    path.resize(len);
    return fs::path(path);
}
fs::path tools() {
    return compiler_image().parent_path();
}
} // namespace hap::driver
