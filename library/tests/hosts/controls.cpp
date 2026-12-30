// Test-only Win32 primitives. Only the supervised child's own HWNDs are
// addressable. Captions are hex-encoded UTF-8 so multiline edits stay intact.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
DWORD pid;
bool owned(HWND w) {
    DWORD id{};
    GetWindowThreadProcessId(w, &id);
    return id == pid;
}
void require(bool ok) {
    if (!ok) throw std::runtime_error("Win32 control operation failed");
}
DWORD_PTR send(HWND w, UINT msg, WPARAM wp = 0, LPARAM lp = 0) {
    DWORD_PTR result{};
    require(owned(w) && SendMessageTimeoutW(w, msg, wp, lp, SMTO_ABORTIFHUNG, 3000, &result));
    return result;
}
std::string hex(const wchar_t* text) {
    char bytes[4096];
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, bytes, sizeof(bytes), nullptr, nullptr);
    require(n > 0);
    std::string result;
    for (int i = 0; i < n - 1; ++i) {
        auto c = static_cast<unsigned char>(bytes[i]);
        result += "0123456789abcdef"[c >> 4];
        result += "0123456789abcdef"[c & 15];
    }
    return result;
}
BOOL CALLBACK collect(HWND w, LPARAM list) {
    if (owned(w)) reinterpret_cast<std::vector<HWND>*>(list)->push_back(w);
    return TRUE;
}
void list(HWND parent) {
    std::vector<HWND> items;
    if (parent) EnumChildWindows(parent, collect, reinterpret_cast<LPARAM>(&items));
    else EnumWindows(collect, reinterpret_cast<LPARAM>(&items));
    std::cout << '[';
    bool first = true;
    for (auto w : items) {
        if (!owned(w)) continue;
        wchar_t name[256]{}, text[1024]{};
        if (!GetClassNameW(w, name, 256)) continue;
        auto style = static_cast<DWORD>(GetWindowLongW(w, GWL_STYLE));
        if (_wcsicmp(name, L"edit") || !(style & ES_PASSWORD))
            send(w, WM_GETTEXT, 1024, reinterpret_cast<LPARAM>(text));
        if (!first) std::cout << ',';
        first = false;
        std::cout << "{\"id\":" << reinterpret_cast<uintptr_t>(w) << ",\"kind\":\"" << hex(name)
                  << "\",\"label\":\"" << hex(text) << "\",\"style\":" << style << '}';
    }
    std::cout << "]\n";
}
void control(const std::string& line) {
    std::istringstream input(line);
    std::string op;
    uintptr_t id{}, a{}, b{}, c{};
    require(bool(input >> op >> id));
    auto w = reinterpret_cast<HWND>(id);
    require(owned(w) || (op == "list" && !id));
    if (op == "list") return list(w);
    if (op == "edit") {
        std::string bytes;
        std::getline(input, bytes);
        if (!bytes.empty()) bytes.erase(0, 1);
        std::wstring text(bytes.size() + 1, 0);
        require(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.c_str(), -1, text.data(),
                                    static_cast<int>(text.size())) > 0);
        std::cout << send(w, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(text.c_str()));
    } else if (op == "bounds" || op == "workarea") {
        RECT r{};
        if (op == "workarea") {
            MONITORINFO info{sizeof(info)};
            require(GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &info));
            r = info.rcWork;
        } else {
            require(GetWindowRect(w, &r));
        }
        std::cout << '[' << r.left << ',' << r.top << ',' << r.right << ',' << r.bottom << ']';
    } else if (op == "hand") {
        // GetCursor reads the calling thread's input queue. Share only the
        // supervised window's queue while testing hover without moving the mouse.
        auto caller = GetCurrentThreadId();
        auto target = GetWindowThreadProcessId(w, nullptr);
        require(AttachThreadInput(caller, target, TRUE));
        auto previous = SetCursor(LoadCursor(nullptr, IDC_ARROW));
        DWORD_PTR handled{};
        auto ok = SendMessageTimeoutW(w, WM_SETCURSOR, id, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE),
                                      SMTO_ABORTIFHUNG, 3000, &handled);
        bool hand = GetCursor() == LoadCursor(nullptr, IDC_HAND);
        SetCursor(previous);
        require(AttachThreadInput(caller, target, FALSE) && ok);
        std::cout << hand;
    } else if (op == "minimum") {
        MINMAXINFO m{};
        send(w, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&m));
        std::cout << '[' << m.ptMinTrackSize.x << ',' << m.ptMinTrackSize.y << ']';
    } else if (op == "style") std::cout << static_cast<DWORD>(GetWindowLongW(w, GWL_STYLE));
    else if (op == "enabled") std::cout << IsWindowEnabled(w);
    else if (op == "visible") std::cout << IsWindowVisible(w);
    else if (op == "dpi") std::cout << GetDpiForWindow(w);
    else if (op == "resize") {
        require(bool(input >> a >> b));
        std::cout << SetWindowPos(w, nullptr, 0, 0, static_cast<int>(a), static_cast<int>(b),
                                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    } else if (op == "key") {
        require(bool(input >> a));
        std::cout << PostMessageW(w, WM_KEYDOWN, a, 0);
    } else {
        require(op == "send" && bool(input >> a >> b >> c));
        std::cout << send(w, static_cast<UINT>(a), b, c);
    }
    std::cout << '\n';
}
} // namespace

int controls(const wchar_t* exe, wchar_t* command) {
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    auto out = CreateFileW(L"window.stdout", GENERIC_WRITE, 0, &security, CREATE_ALWAYS, 0, nullptr);
    if (out == INVALID_HANDLE_VALUE) return 125;
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdOutput = out;
    start.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION process{};
    auto ok = CreateProcessW(exe, command, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr,
                             &start, &process);
    CloseHandle(out);
    if (!ok) return 125;
    CloseHandle(process.hThread);
    pid = process.dwProcessId;
    try {
        std::string line;
        while (std::getline(std::cin, line)) {
            control(line);
            std::cout.flush();
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        CloseHandle(process.hProcess);
        return 125;
    }
    DWORD code{};
    ok = WaitForSingleObject(process.hProcess, 45000) == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    return ok ? static_cast<int>(code) : 125;
}
