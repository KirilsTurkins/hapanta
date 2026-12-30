#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"

#ifdef _WIN32
#include "standard/desktop/native_ui.hpp"
#include <windowsx.h>
#include <objbase.h>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")

namespace hap::rt::lib::ui::win {
namespace {
constexpr auto class_name = L"Hapanta.Application.1";
bool initialize() {
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS |
                                                        ICC_TAB_CLASSES | ICC_BAR_CLASSES};
    if (!InitCommonControlsEx(&controls))
        return false;
    WNDCLASSEXW type{};
    type.cbSize = sizeof(type);
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpfnWndProc = WindowHost::procedure;
    type.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    type.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    type.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    type.lpszClassName = class_name;
    return RegisterClassExW(&type) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}
// Use the nearest work area even when the owner requested a wider frame.
// A change of monitor must never leave the title bar offscreen on open.
RECT work_area(HWND w) {
    MONITORINFO info{sizeof(info)};
    if (GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &info))
        return info.rcWork;
    RECT fallback{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &fallback, 0);
    return fallback;
}
SIZE dimensions(const V& size, UINT dpi, RECT area) {
    auto logical = [&](size_t i) { return MulDiv(static_cast<int>(count(cell(size, i))), dpi, 96); };
    return {std::min<LONG>(logical(0), area.right - area.left),
            std::min<LONG>(logical(1), area.bottom - area.top)};
}
struct Environment {
    DPI_AWARENESS_CONTEXT old = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    ~Environment() {
        if (SUCCEEDED(com))
            CoUninitialize();
        if (old)
            SetThreadDpiAwarenessContext(old);
    }
};
} // namespace
WindowHost::WindowHost(Machine& state, std::deque<Event>& events, Frame current, bool invisible)
    : machine(state), queue(events), frame(std::move(current)), hidden(invisible) {
    auto title = wide(frame->title);
    dpi = GetDpiForSystem();
    auto preferred = dimensions(frame->size, dpi, work_area(nullptr));
    window = CreateWindowExW(WS_EX_CONTROLPARENT | (hidden ? WS_EX_TOOLWINDOW : 0), class_name, title.c_str(),
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VSCROLL, CW_USEDEFAULT, CW_USEDEFAULT,
                             preferred.cx, preferred.cy, nullptr, nullptr, GetModuleHandleW(nullptr), this);
    require(window, "could not open a window");
    icons();
    auto area = work_area(window);
    auto actual = dimensions(frame->size, GetDpiForWindow(window), area);
    RECT bounds{};
    if (frame->centered) {
        bounds.left = area.left + (area.right - area.left - actual.cx) / 2;
        bounds.top = area.top + (area.bottom - area.top - actual.cy) / 2;
    } else {
        GetWindowRect(window, &bounds);
        bounds.left = std::clamp(bounds.left, area.left, area.right - actual.cx);
        bounds.top = std::clamp(bounds.top, area.top, area.bottom - actual.cy);
    }
    SetWindowPos(window, nullptr, bounds.left, bounds.top, actual.cx, actual.cy,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    fonts();
    (void)CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER,
                           IID_PPV_ARGS(&accessibility));
}
WindowHost::~WindowHost() {
    updating = true;
    for (auto& pair : children)
        release(pair.second);
    if (window)
        DestroyWindow(window);
    if (small_icon)
        DestroyIcon(small_icon);
    if (large_icon)
        DestroyIcon(large_icon);
    if (accessibility)
        accessibility->Release();
    for (const auto& [_, face] : faces)
        DeleteObject(face);
}
void WindowHost::fonts() {
    dpi = GetDpiForWindow(window);
    HIGHCONTRASTW high{sizeof(HIGHCONTRASTW)};
    contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(high), &high, 0) &&
               (high.dwFlags & HCF_HIGHCONTRASTON);
    BOOL animate = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0))
        motion = animate != FALSE;
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi))
        throw std::invalid_argument("could not load system typography");
    system_font = metrics.lfMessageFont;
    system_font.lfHeight = std::min<LONG>(system_font.lfHeight, -px(16));
    auto old = std::move(faces);
    faces.clear();
    font = typography(Appearance{}, "body");
    for (const auto& [_, face] : old)
        DeleteObject(face);
}
// Materialise only the faces actually measured on this DPI. Store numeric
// keys so arbitrary strings in a view can never grow the font cache.
HFONT WindowHost::typography(const Appearance& style, std::string_view role) const {
    int family = role == "code" || style.family == "mono" ? 2 : style.family == "serif" ? 1 : 0;
    auto type = machine.typeface(role);
    int size = type.size, weight = type.bold ? FW_SEMIBOLD : FW_NORMAL;
    int height = MulDiv(system_font.lfHeight, size * style.font_size, 256);
    auto key = std::tuple(family, height, weight);
    if (auto it = faces.find(key); it != faces.end())
        return it->second;
    LOGFONTW spec = system_font;
    spec.lfHeight = height;
    spec.lfWeight = weight;
    if (family)
        wcscpy_s(spec.lfFaceName, family == 2 ? L"Consolas" : L"Georgia");
    auto handle = CreateFontIndirectW(&spec);
    require(handle, "could not create window font");
    return faces[key] = handle;
}
void WindowHost::present() {
    if (hidden)
        return;
    if (!shown) {
        shown = true;
        ShowWindow(window, SW_SHOWNORMAL);
        UpdateWindow(window);
    }
    if (GetActiveWindow() != window)
        return;
    auto wanted = machine.focused.at(frame->key);
    auto active = handles.find(GetFocus());
    if (active != handles.end() && active->second->key == wanted && IsWindowEnabled(active->first))
        return;
    for (auto& pair : children) {
        auto& control = pair.second;
        if (control.key == wanted && !control.command.empty() && IsWindowEnabled(control.handle)) {
            if ((control.kind == "tabs" || control.kind == "segmented" || control.kind == "radioGroup") &&
                !(GetWindowLongPtrW(control.handle, GWL_STYLE) & WS_TABSTOP))
                continue;
            SetFocus(control.handle);
            break;
        }
    }
}
void WindowHost::update(Frame current) {
    if (frame->tree.modal != current->tree.modal) {
        if (frame->tree.modal.empty())
            page_offset = offset;
        offset = current->tree.modal.empty() ? page_offset : 0;
    }
    frame = std::move(current);
    ++generation;
    SetWindowTextW(window, wide(frame->title).c_str());
    arrange();
    present();
}
LRESULT CALLBACK WindowHost::procedure(HWND target, UINT event, WPARAM w, LPARAM l) {
    auto self = reinterpret_cast<WindowHost*>(GetWindowLongPtrW(target, GWLP_USERDATA));
    if (event == WM_NCCREATE) {
        auto create = reinterpret_cast<CREATESTRUCTW*>(l);
        self = static_cast<WindowHost*>(create->lpCreateParams);
        self->window = target;
        SetWindowLongPtrW(target, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (self && !self->error) {
        try {
            return self->message(event, w, l);
        } catch (...) {
            self->error = std::current_exception();
            return 0;
        }
    }
    return DefWindowProcW(target, event, w, l);
}
LRESULT WindowHost::message(UINT event, WPARAM w, LPARAM l) {
    switch (event) {
    case WM_GETMINMAXINFO: {
        auto info = reinterpret_cast<MINMAXINFO*>(l);
        auto minimum = dimensions(frame->minimum, dpi, work_area(window));
        info->ptMinTrackSize = {minimum.cx, minimum.cy};
        return 0;
    }
    case WM_CLOSE:
        queue.push_back({frame, "", "close", {}});
        return 0;
    case WM_SIZE:
        if (font && w != SIZE_MINIMIZED)
            arrange();
        return 0;
    case WM_DPICHANGED: {
        auto r = *reinterpret_cast<RECT*>(l);
        icons();
        fonts();
        SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        arrange();
        return 0;
    }
    case WM_SETTINGCHANGE:
        if (font) {
            fonts();
            arrange();
        }
        return 0;
    case WM_MOUSEWHEEL:
        wheel({GET_X_LPARAM(l), GET_Y_LPARAM(l)}, GET_WHEEL_DELTA_WPARAM(w) * px(54) / WHEEL_DELTA);
        return 0;
    case WM_HSCROLL:
    case WM_VSCROLL: {
        if (l) {
            auto control = reinterpret_cast<HWND>(l);
            auto it = handles.find(control);
            if (it != handles.end() && it->second->kind == "slider") {
                if (!updating) {
                    const auto& node = frame->tree.find(it->second->key);
                    auto tick = SendMessageW(control, TBM_GETPOS, 0, 0);
                    auto value =
                        node.style.rtl ? node.maximum - node.step * tick : node.minimum + node.step * tick;
                    if (value != node.position)
                        send(*it->second, "change", integer(value));
                }
                return 0;
            }
            pan(control, LOWORD(w));
            return 0;
        }
        SCROLLINFO info{sizeof(info), SIF_TRACKPOS};
        GetScrollInfo(window, SB_VERT, &info);
        switch (LOWORD(w)) {
        case SB_TOP:
            scroll(0);
            break;
        case SB_BOTTOM:
            scroll(extent);
            break;
        case SB_PAGEUP:
            scroll(offset - viewport);
            break;
        case SB_PAGEDOWN:
            scroll(offset + viewport);
            break;
        case SB_LINEUP:
            scroll(offset - px(28));
            break;
        case SB_LINEDOWN:
            scroll(offset + px(28));
            break;
        case SB_THUMBTRACK:
            scroll(info.nTrackPos);
            break;
        }
        return 0;
    }
    case WM_COMMAND: {
        auto it = handles.find(reinterpret_cast<HWND>(l));
        if (!updating && it != handles.end())
            command(*it->second, HIWORD(w));
        return 0;
    }
    case WM_NOTIFY: {
        auto header = reinterpret_cast<NMHDR*>(l);
        if (header && header->code == NM_CUSTOMDRAW)
            return paintRows(header->hwndFrom, header);
        notify(header);
        return 0;
    }
    case WM_DRAWITEM:
        if (l)
            draw(*reinterpret_cast<DRAWITEMSTRUCT*>(l));
        return TRUE;
    case WM_ERASEBKGND:
        if (font) {
            paint(reinterpret_cast<HDC>(w));
            return 1;
        }
        break;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        auto dc = reinterpret_cast<HDC>(w);
        auto widget = handles.find(reinterpret_cast<HWND>(l));
        if (widget == handles.end())
            break;
        auto& control = *widget->second;
        SetBkColor(dc, control.paper);
        SetTextColor(dc, IsWindowEnabled(widget->first) ? control.ink : GetSysColor(COLOR_GRAYTEXT));
        SetDCBrushColor(dc, control.paper);
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    }
    return DefWindowProcW(window, event, w, l);
}
V run(const std::shared_ptr<Port>& port, const V& program, Site site) {
    static const auto available = initialize();
    if (!available)
        return outcome("unavailable");
    Environment native;
    Machine machine(program, site);
    std::deque<Event> inbox;
    std::map<std::string, std::unique_ptr<WindowHost>> displays;
    size_t version = 0;
    bool started = false, quit = false;
    for (;;) {
        Scope frame;
        if (version != machine.revision) {
            version = machine.revision;
            std::set<std::string> keep;
            for (auto& current : machine.windows) {
                keep.insert(current->key);
                auto& view = displays[current->key];
                if (!view)
                    view = std::make_unique<WindowHost>(machine, inbox, current, port->hidden);
                view->update(current);
            }
            std::erase_if(displays, [&](auto& entry) { return !keep.contains(entry.first); });
            if (!started) {
                ready();
                started = true;
            }
        }
        for (auto& pair : displays)
            if (pair.second->error)
                std::rethrow_exception(pair.second->error);
        if (displays.empty() || stopping() || quit)
            break;
        if (!inbox.empty()) {
            auto input = std::move(inbox.front());
            inbox.pop_front();
            auto dest = displays.find(input.owner->key);
            if (dest == displays.end())
                continue;
            auto& host = *dest->second;
            Gesture gesture(activate(host.window));
            if (input.action == "close")
                machine.close(input.owner->key);
            else if (host.frame->tree.contains(input.key)) {
                auto& node = host.frame->tree.find(input.key);
                auto& prior = input.owner->tree.find(input.key);
                if (node.kind != prior.kind)
                    continue;
                if (input.owner != host.frame && node.rows) {
                    // Resolve queued clicks by the identity of the row in
                    // the displayed frame. A resort cannot retarget them.
                    auto index = count(input.value);
                    if (input.action == "reveal" || !prior.rows->loaded(index))
                        continue;
                    auto same = node.rows->position(prior.rows->key(index));
                    if (!same)
                        continue;
                    input.value = natural(*same);
                }
                machine.activate(host.frame, node, input.action, input.value);
            }
            continue;
        }
        if (machine.terminal())
            continue;
        MSG msg{};
        if (!PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            MsgWaitForMultipleObjectsEx(0, nullptr, machine.jobs.empty() ? 100 : 12, QS_ALLINPUT,
                                        MWMO_INPUTAVAILABLE);
            continue;
        }
        if (msg.message == WM_QUIT) {
            quit = true;
            continue;
        }
        bool used = false;
        if (msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST) {
            for (auto& pair : displays) {
                auto handle = pair.second->window;
                if ((msg.hwnd == handle || IsChild(handle, msg.hwnd)) &&
                    (pair.second->shortcut(msg) || IsDialogMessageW(handle, &msg))) {
                    used = true;
                    break;
                }
            }
        }
        if (!used) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    machine.shutdown();
    return tag("closed", machine.model);
}
} // namespace hap::rt::lib::ui::win
#else
#include "standard/desktop/surface.hpp"
#endif

namespace hap::rt::lib {
HAP_GRANT(window) {
    require(value.empty() || value == "hidden", "unknown window grant");
    auto port = std::make_shared<ui::Port>();
    port->hidden = value == "hidden";
    return resource(port);
}
HAP_STD(window,Open) {
    auto port = handle<ui::Port>(a);
    if (port->busy.exchange(true))
        return outcome("unavailable");
    struct Release {
        ui::Port& port;
        ~Release() {
            port.busy = false;
        }
    } release{*port};
#ifdef _WIN32
    return ui::win::run(port, b, site);
#else
    return ui::display::run(port, b, site);
#endif
}
} // namespace hap::rt::lib
