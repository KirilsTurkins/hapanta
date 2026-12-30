#include "standard/desktop/native_ui.hpp"

#include <windowsx.h>
#include <cmath>

namespace hap::rt::lib::ui::win {
namespace {
int bounded(int pos, int extent, int viewport) {
    return std::clamp(pos, 0, std::max(0, extent - viewport));
}
} // namespace
void WindowHost::clip(Widget& widget) {
    auto hwnd = widget.handle;
    RECT rect{};
    GetWindowRect(hwnd, &rect);
    MapWindowPoints(nullptr, window, reinterpret_cast<LPPOINT>(&rect), 2);
    auto area = rect;
    for (auto& key : widget.ancestors) {
        auto limit = viewports.at(key).bounds;
        if (!IntersectRect(&area, &area, &limit))
            break;
    }
    const bool full = EqualRect(&area, &rect) != FALSE;
    if (full && !widget.clipped)
        return;
    if (full) {
        SetWindowRgn(hwnd, nullptr, TRUE);
        widget.clipped = false;
        return;
    }
    OffsetRect(&area, -rect.left, -rect.top);
    if (widget.clipped && EqualRect(&area, &widget.region))
        return;
    auto region = CreateRectRgnIndirect(&area);
    // Windows owns the region after a successful transfer.
    if (!region || !SetWindowRgn(hwnd, region, TRUE)) {
        if (region)
            DeleteObject(region);
        throw std::runtime_error("cannot clip scroll content");
    }
    widget.clipped = true;
    widget.region = area;
}
int WindowHost::pane(const Node& node, int x, int y, int width) {
    auto& scroll = viewports[node.key];
    auto& p = node.properties;
    bool horizontal = name(p, "axis") == "horizontal";
    if (scroll.horizontal != horizontal)
        scroll.offset = 0;
    scroll.horizontal = horizontal;
    scroll.generation = generation;
    auto bar = px(19);
    int h = px(static_cast<int>(count(field(p, "viewport"))));
    int content_width = horizontal ? std::max(width, px(static_cast<int>(count(field(p, "extent")))))
                                   : std::max(1, width - bar);
    scroll.viewport = horizontal ? width : h;
    scroll.bounds = {x, y, x + (horizontal ? width : content_width), horizontal ? LONG_MAX : y + h};
    layers.push_back(node.key);
    int height = place(node.children.at(0), horizontal ? x - scroll.offset : x,
                       horizontal ? y : y - scroll.offset, content_width);
    layers.pop_back();
    if (horizontal) {
        h = height;
        scroll.bounds.bottom = y + h;
    }
    scroll.extent = horizontal ? content_width : height;
    auto position = bounded(scroll.offset, scroll.extent, scroll.viewport);
    if (position != scroll.offset) {
        scroll.offset = position;
        repeat_layout = true;
    }
    auto& widget = control(node, horizontal ? "horizontal" : "vertical", L"SCROLLBAR",
                           horizontal ? SBS_HORZ : SBS_VERT, "", horizontal ? x : x + content_width,
                           horizontal ? y + h : y, horizontal ? width : bar, horizontal ? bar : h);
    SCROLLINFO info{sizeof(info),
                    SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL,
                    0,
                    std::max(0, scroll.extent - 1),
                    static_cast<UINT>(std::max(0, scroll.viewport)),
                    position,
                    0};
    SetScrollInfo(widget.handle, SB_CTL, &info, TRUE);
    EnableWindow(widget.handle, node.enabled && scroll.extent > scroll.viewport);
    return h + (horizontal ? bar : 0);
}
bool WindowHost::pan(const std::string& key, int pos) {
    auto& state = viewports.at(key);
    auto next = bounded(pos, state.extent, state.viewport);
    if (state.offset == next)
        return false;
    state.offset = next;
    arrange();
    return true;
}
void WindowHost::pan(HWND control, unsigned code) {
    if (updating)
        return;
    auto i = handles.find(control);
    if (i == handles.end())
        return;
    auto key = i->second->key;
    auto& state = viewports.at(key);
    int pos = state.offset;
    SCROLLINFO info{sizeof(info), SIF_TRACKPOS};
    switch (code) {
    case SB_TOP:
        pos = 0;
        break;
    case SB_BOTTOM:
        pos = state.extent;
        break;
    case SB_PAGEUP:
        pos -= state.viewport;
        break;
    case SB_PAGEDOWN:
        pos += state.viewport;
        break;
    case SB_LINEUP:
        pos -= px(28);
        break;
    case SB_LINEDOWN:
        pos += px(28);
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        if (GetScrollInfo(control, SB_CTL, &info))
            pos = info.nTrackPos;
        break;
    }
    (void)pan(key, pos);
}
void WindowHost::wheel(POINT mouse, int amount) {
    ScreenToClient(window, &mouse);
    auto control = ChildWindowFromPointEx(window, mouse, CWP_SKIPDISABLED | CWP_SKIPINVISIBLE);
    auto it = handles.find(control);
    if (it != handles.end()) {
        auto parents = it->second->ancestors;
        if (it->second->kind == "scroll")
            parents.push_back(it->second->key);
        for (auto i = parents.rbegin(); i != parents.rend(); ++i)
            if (pan(*i, viewports.at(*i).offset - amount))
                return;
    }
    scroll(offset - amount);
}
void WindowHost::reveal(const Widget& widget) {
    auto parents = widget.ancestors;
    RECT r{};
    auto bounds = [&] {
        GetWindowRect(widget.handle, &r);
        MapWindowPoints(nullptr, window, reinterpret_cast<LPPOINT>(&r), 2);
    };
    for (auto i = parents.rbegin(); i != parents.rend(); ++i) {
        auto& state = viewports.at(*i);
        bounds();
        auto a = state.horizontal ? r.left - state.bounds.left : r.top - state.bounds.top;
        auto b = state.horizontal ? r.right - state.bounds.right : r.bottom - state.bounds.bottom;
        if (a < 0 || (b > 0 && b >= a))
            (void)pan(*i, state.offset + a);
        else if (b > 0)
            (void)pan(*i, state.offset + b);
    }
    bounds();
    if (r.top < 0)
        scroll(offset + r.top - px(8));
    else if (r.bottom > viewport)
        scroll(offset + r.bottom - viewport + px(8));
}
int WindowHost::split(const Node& node, int x, int y, int width) {
    auto& p = node.properties;
    auto& pane = splits[node.key];
    auto handle = px(15);
    pane.generation = generation;
    pane.origin = x;
    pane.width = width - handle;
    pane.first = px(node.minimum);
    pane.last = pane.width - px(node.maximum);
    if (pane.ratio < 0)
        pane.ratio = double(node.position) / 100;
    pane.reverse = node.style.rtl;
    if (pane.first > pane.last) {
        auto top = place(node.children.at(0), x, y, width);
        auto gap = px(node.style.gap);
        return top + gap + place(node.children.at(1), x, y + top + gap, width);
    }
    int left = std::clamp(static_cast<int>(std::lround(pane.ratio * pane.width)), pane.first, pane.last);
    int right = pane.width - left;
    int a = place(node.children.at(0), pane.reverse ? x + right + handle : x, y, left);
    int b = place(node.children.at(1), pane.reverse ? x : x + left + handle, y, right);
    auto h = std::max({a, b, px(36)});
    auto caption =
        name(p, "label", "Resize panes") + " " + std::to_string(MulDiv(left, 100, pane.width)) + "%";
    control(node, "divide", L"BUTTON", BS_OWNERDRAW | WS_TABSTOP | BS_NOTIFY, caption,
            x + (pane.reverse ? right : left), y, handle, h);
    return h;
}
LRESULT CALLBACK WindowHost::divider(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id,
                                     DWORD_PTR data) {
    if (event == WM_NCDESTROY)
        RemoveWindowSubclass(control, divider, id);
    auto host = reinterpret_cast<WindowHost*>(data);
    auto it = host->handles.find(control);
    if (it == host->handles.end() || host->updating)
        return DefSubclassProc(control, event, w, l);
    try {
        auto& pane = host->splits.at(it->second->key);
        auto adjust = [&](int pos) {
            if (pane.width <= 0 || pane.first > pane.last)
                return;
            pane.ratio = double(std::clamp(pos, pane.first, pane.last)) / pane.width;
            host->arrange();
        };
        switch (event) {
        case WM_GETDLGCODE:
            return DLGC_WANTARROWS;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32644)));
            return TRUE;
        case WM_LBUTTONDOWN:
            SetFocus(control);
            SetCapture(control);
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == control)
                ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE:
            if (GetCapture() == control && (w & MK_LBUTTON)) {
                POINT pt{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
                MapWindowPoints(control, host->window, &pt, 1);
                int shift = pt.x - pane.origin - host->px(7);
                adjust(pane.reverse ? pane.width - shift : shift);
            }
            return 0;
        case WM_KEYDOWN: {
            auto delta = host->px(GetKeyState(VK_SHIFT) < 0 ? 1 : 12);
            auto pos = static_cast<int>(std::lround(pane.width * pane.ratio));
            if (w == VK_HOME)
                adjust(pane.first);
            else if (w == VK_END)
                adjust(pane.last);
            else if (w == VK_LEFT || w == VK_RIGHT)
                adjust(pos + (((w == VK_RIGHT) != pane.reverse) ? delta : -delta));
            return 0;
        }
        }
    } catch (...) {
        host->error = std::current_exception();
        return 0;
    }
    return DefSubclassProc(control, event, w, l);
}
} // namespace hap::rt::lib::ui::win
