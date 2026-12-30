#include "standard/data/providers.hpp"
#include "standard/data/scope.hpp"
#include "standard/desktop/windows.hpp"
#include "standard/security/grant.hpp"
#include "standard/system/keyboard.hpp"

namespace hap::rt::lib {
namespace {
struct Terminal final : Opaque {};
struct Screen final : Opaque {
    Keyboard keyboard;
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE), output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD in_mode{}, out_mode{};
    UINT page{};
    bool changed = false;
    wchar_t high = 0;
    bool close() {
        if (!std::exchange(changed, false))
            return true;
        bool ok = SetConsoleOutputCP(page) != 0;
        ok &= SetConsoleMode(output, out_mode) != 0;
        ok &= SetConsoleMode(input, in_mode) != 0;
        return ok;
    }
    ~Screen() { close(); }
};
struct ConsoleMode {
    HANDLE input;
    DWORD mode;
    ~ConsoleMode() {
        SetConsoleMode(input, mode);
    }
};
bool screen_key(const KEY_EVENT_RECORD& key) {
    // ConPTY can deliver a composed character on Alt release. Each
    // surrogate has its own Alt press and release. Ignore the intervening
    // modifiers without consuming the high surrogate, and ignore ordinary
    // key releases even if they repeat the printable code unit.
    const auto vk = key.wVirtualKeyCode;
    if (!key.bKeyDown)
        return vk == VK_MENU && key.uChar.UnicodeChar != 0;
    return key.uChar.UnicodeChar != 0 || (vk != VK_MENU && vk != VK_SHIFT && vk != VK_CONTROL);
}
} // namespace

HAP_GRANT(terminal) {
    bare(value);
    return resource(std::make_shared<Terminal>());
}
HAP_STD(terminal,Size) {
    handle<Terminal>(a);
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (!GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info))
        return outcome("unavailable");
    const auto& r = info.srWindow;
    return tag("dimensions",
               record({{"columns", integer(1 + r.Right - r.Left)}, {"rows", integer(1 + r.Bottom - r.Top)}}));
}
HAP_STD(terminal,Read) {
    handle<Terminal>(a);
    Keyboard lock;
    if (!lock.acquired)
        return outcome("busy");
    auto input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode{};
    if (!GetConsoleMode(input, &mode) ||
        !SetConsoleMode(input, mode & ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT)))
        return outcome("unavailable");
    ConsoleMode restore{input, mode};
    const auto end = Monotonic::now() + std::chrono::milliseconds(count(b));
    for (;;) {
        context.poll();
        auto left = std::chrono::ceil<std::chrono::milliseconds>(end - Monotonic::now()).count();
        auto state = WaitForSingleObject(input, static_cast<DWORD>(std::clamp<long long>(left, 0, 20)));
        if (state == WAIT_TIMEOUT && left <= 0)
            return outcome("timeout");
        if (state == WAIT_TIMEOUT)
            continue;
        INPUT_RECORD event{};
        DWORD n{};
        if (state != WAIT_OBJECT_0 || !ReadConsoleInputW(input, &event, 1, &n) || !n)
            return outcome("unavailable");
        const auto& key = event.Event.KeyEvent;
        if (event.EventType == KEY_EVENT && key.bKeyDown)
            return tag("key", record({{"virtualKey", natural(key.wVirtualKeyCode)},
                                      {"unit", natural(key.uChar.UnicodeChar)},
                                      {"repeat", natural(key.wRepeatCount)},
                                      {"modifiers", natural(key.dwControlKeyState)}}));
        if (left <= 0)
            return outcome("timeout");
    }
}
HAP_STD(terminal,Open) {
    handle<Terminal>(a);
    auto s = std::make_shared<Screen>();
    if (!s->keyboard.acquired)
        return outcome("busy");
    s->page = GetConsoleOutputCP();
    if (!s->page || !GetConsoleMode(s->input, &s->in_mode) || !GetConsoleMode(s->output, &s->out_mode))
        return outcome("unavailable");
    DWORD mode = (s->in_mode | ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS) &
                 ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT |
                   ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_MOUSE_INPUT);
    if (truth(b))
        mode = (mode | ENABLE_MOUSE_INPUT) & ~ENABLE_QUICK_EDIT_MODE;
    s->changed = true;
    if (!SetConsoleMode(s->input, mode) ||
        !SetConsoleMode(s->output, s->out_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING | ENABLE_PROCESSED_OUTPUT) ||
        !SetConsoleOutputCP(CP_UTF8))
        return outcome("unavailable");
    return tag("opened", resource(s));
}
HAP_STD(terminal,Poll) {
    auto s = handle<Screen>(a);
    auto end = Monotonic::now() + std::chrono::milliseconds(count(b));
    for (;;) {
        context.poll();
        auto left = std::chrono::ceil<std::chrono::milliseconds>(end - Monotonic::now()).count();
        auto status = WaitForSingleObject(s->input, static_cast<DWORD>(std::clamp<long long>(left, 0, 20)));
        if (status == WAIT_TIMEOUT && left > 0)
            continue;
        if (status == WAIT_TIMEOUT)
            return outcome("timeout");
        INPUT_RECORD event{};
        DWORD n{};
        if (status != WAIT_OBJECT_0 || !ReadConsoleInputW(s->input, &event, 1, &n) || !n)
            return outcome("unavailable");
        if (event.EventType == WINDOW_BUFFER_SIZE_EVENT)
            return outcome("resize");
        if (event.EventType == MOUSE_EVENT) {
            const auto& m = event.Event.MouseEvent;
            if (m.dwEventFlags == MOUSE_WHEELED ||
                (!m.dwEventFlags && (m.dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED))) {
                CONSOLE_SCREEN_BUFFER_INFO info{};
                if (!GetConsoleScreenBufferInfo(s->output, &info))
                    return outcome("unavailable");
                int wheel = m.dwEventFlags == MOUSE_WHEELED ? static_cast<short>(HIWORD(m.dwButtonState)) : 0;
                return tag("pointer", record({{"x", integer(m.dwMousePosition.X - info.srWindow.Left)},
                                              {"y", integer(m.dwMousePosition.Y - info.srWindow.Top)},
                                              {"wheel", integer(wheel)}}));
            }
        }
        if (event.EventType == KEY_EVENT && screen_key(event.Event.KeyEvent)) {
            const auto& k = event.Event.KeyEvent;
            auto c = k.uChar.UnicodeChar;
            if (c >= 0xd800 && c <= 0xdbff) {
                s->high = c;
                continue;
            }
            std::wstring chars;
            if (c >= 0xdc00 && c <= 0xdfff) {
                chars += s->high ? s->high : L'\ufffd';
                if (s->high)
                    chars += c;
            } else if (c)
                chars += c;
            s->high = 0;
            return tag("key", record({{"virtualKey", natural(k.wVirtualKeyCode)},
                                      {"text", text(narrow(chars))},
                                      {"repeat", natural(k.wRepeatCount)},
                                      {"modifiers", natural(k.dwControlKeyState)}}));
        }
        if (left <= 0)
            return outcome("timeout");
    }
}
HAP_STD(terminal,Close) {
    return handle<Screen>(b)->close() ? outcome("closed") : tag("closeFailed", text("terminal mode"));
}
} // namespace hap::rt::lib
