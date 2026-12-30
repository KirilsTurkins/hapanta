// Test-only Win32 boundary. WithPipes supervises this process and its
// descendants in one job. Its fixed spawn grant cannot select the different
// fixture images compiled in the private working directory during a test.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <cstdio>
#include <iostream>
#include <string>
#include <string_view>

// The child launcher quotes every argument, including argv[0]. Retain its
// exact spelling for the target, including embedded quotes and empty args.
static wchar_t* tail() {
    wchar_t* cursor = GetCommandLineW();
    for (int i = 0; i != 2; ++i) {
        if (*cursor++ != L'"')
            return nullptr;
        cursor = wcschr(cursor, L'"');
        if (!cursor || *++cursor != L' ')
            return nullptr;
        ++cursor;
    }
    return cursor;
}

// Read the short-lived publication without excluding the server's delete
// handle. The same read-only boundary admits guide and toolchain evidence
// outside the test's writable scratch grant.
static int read_file(const wchar_t* path) {
    auto file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return 2;
    char data[16384];
    DWORD size{};
    bool good = true;
    for (;;) {
        good = ReadFile(file, data, sizeof(data), &size, nullptr) != 0;
        if (!good || !size)
            break;
        if (fwrite(data, 1, size, stdout) != size) {
            good = false;
            break;
        }
    }
    CloseHandle(file);
    return good ? 0 : 1;
}

int controls(const wchar_t*, wchar_t*);

int wmain(int argc, wchar_t** argv) {
    if (argc < 3)
        return 2;
    _setmode(_fileno(stdout), _O_BINARY);
    // WithPipes starts in the executable directory. Use the private root
    // passed explicitly by the profile for scratch outputs and child cwd.
    wchar_t work[32768]{};
    auto length = GetEnvironmentVariableW(L"TEMP", work, 32768);
    if (!length || length >= 32768 || !SetCurrentDirectoryW(work)) return 125;
    std::wstring_view action = argv[1];
    if (action == L"read")
        return read_file(argv[2]);
    if (action == L"window" && tail())
        return controls(argv[2], tail());
    if (action != L"exec")
        return 2;
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    start.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    start.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION process{};
    auto* cmd = tail();
    if (!cmd || !CreateProcessW(argv[2], cmd, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr,
                                &start, &process)) {
        std::cerr << "Cannot launch fixture, Windows error " << GetLastError() << '\n';
        return 125;
    }
    CloseHandle(process.hThread);
    DWORD code{};
    bool ok = WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
              GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    return ok ? static_cast<int>(code) : 125;
}
