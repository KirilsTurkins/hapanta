#include "standard/desktop/native_ui.hpp"

#include <charconv>

namespace hap::rt::lib::ui::win {
COLORREF rgb(const std::string& value) {
    unsigned code = 0;
    std::from_chars(value.data() + 1, value.data() + 7, code, 16);
    return RGB(code >> 16, code >> 8, code);
}
namespace {
void box(HDC dc, RECT r, COLORREF fill, COLORREF edge, int radius) {
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, fill);
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCPenColor(dc, edge);
    if (radius)
        RoundRect(dc, r.left, r.top, r.right, r.bottom, 2 * radius, 2 * radius);
    else
        Rectangle(dc, r.left, r.top, r.right, r.bottom);
}
void fill(HDC dc, const RECT& rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
struct Saved {
    HDC dc;
    int index;
    explicit Saved(HDC handle) : dc(handle), index(SaveDC(handle)) {}
    ~Saved() {
        RestoreDC(dc, index);
    }
};
} // namespace

COLORREF mix(COLORREF a, COLORREF b, int percent) {
    auto channel = [percent](int first, int second) {
        return (first * (100 - percent) + second * percent + 50) / 100;
    };
    return RGB(channel(GetRValue(a), GetRValue(b)), channel(GetGValue(a), GetGValue(b)),
               channel(GetBValue(a), GetBValue(b)));
}

Paint::Paint(const Appearance& a, bool contrast) {
    if (contrast) {
        canvas = surface = inset = GetSysColor(COLOR_WINDOW);
        ink = muted = tone = edge = critical = GetSysColor(COLOR_WINDOWTEXT);
        accent = accent_ink = GetSysColor(COLOR_HIGHLIGHT);
        on_accent = GetSysColor(COLOR_HIGHLIGHTTEXT);
        return;
    }
    canvas = rgb(a.canvas);
    surface = rgb(a.surface);
    inset = rgb(a.inset);
    ink = rgb(a.ink);
    muted = rgb(a.muted);
    edge = rgb(a.edge);
    accent = rgb(a.accent);
    accent_ink = rgb(a.accent_ink);
    on_accent = rgb(a.on_accent);
    critical = rgb(a.critical);
    tone = a.tone == "accent"     ? accent_ink
           : a.tone == "muted"    ? muted
           : a.tone == "positive" ? rgb(a.positive)
           : a.tone == "warning"  ? rgb(a.warning)
           : a.tone == "critical" ? critical
                                  : ink;
}

size_t WindowHost::surface(RECT bounds, COLORREF paper, COLORREF edge, int radius) {
    RECT clip{};
    GetClientRect(window, &clip);
    for (auto& key : layers)
        IntersectRect(&clip, &clip, &viewports.at(key).bounds);
    surfaces.push_back({bounds, clip, paper, edge, CLR_INVALID, radius});
    return surfaces.size() - 1;
}

// Draw the parent in visual order. Child windows own their own clipped
// regions, including focus and caret painting.
void WindowHost::paint(HDC dc) {
    Saved whole(dc);
    RECT client{};
    GetClientRect(window, &client);
    auto theme = Paint(frame->tree.visible().style, contrast);
    auto canvas = contrast || frame->tree.modal.empty() ? theme.canvas : mix(theme.canvas, 0, 15);
    fill(dc, client, canvas);
    for (const auto& layer : surfaces) {
        if (!RectVisible(dc, &layer.bounds))
            continue;
        Saved region(dc);
        auto clip = layer.clip;
        IntersectClipRect(dc, clip.left, clip.top, clip.right, clip.bottom);
        auto bounds = layer.bounds;
        if (layer.raised && !contrast) {
            RECT shadow = bounds;
            OffsetRect(&shadow, 0, px(3));
            auto color = mix(canvas, 0, 7);
            box(dc, shadow, color, color, layer.radius);
        }
        bool focused = layer.editor && GetFocus() == layer.editor;
        if (focused) {
            box(dc, bounds, layer.accent, layer.accent, layer.radius);
            InflateRect(&bounds, -px(2), -px(2));
        }
        box(dc, bounds, layer.paper, focused ? layer.paper : layer.edge, layer.radius);
        if (layer.stripe != CLR_INVALID) {
            RECT stripe{bounds.left + px(4), bounds.top + px(8), bounds.left + px(7), bounds.bottom - px(8)};
            box(dc, stripe, layer.stripe, layer.stripe, px(2));
        }
    }
}

// Keep the virtual native list, its keyboard handling and its accessible
// header. Supply only the colours, banding and header face during painting.
LRESULT WindowHost::paintRows(HWND list, NMHDR* header) {
    auto entry = handles.find(list);
    if (contrast || entry == handles.end() || entry->second->part != "rows" ||
        !frame->tree.contains(entry->second->key))
        return CDRF_DODEFAULT;
    auto& widget = *entry->second;
    auto& style = frame->tree.find(widget.key).style;
    auto& draw = *reinterpret_cast<NMCUSTOMDRAW*>(header);
    auto colors = Paint(style, false);
    if (list == header->hwndFrom) {
        if (draw.dwDrawStage == CDDS_PREPAINT)
            return CDRF_NOTIFYITEMDRAW;
        if (draw.dwDrawStage == CDDS_ITEMPREPAINT) {
            auto& row = *reinterpret_cast<NMLVCUSTOMDRAW*>(header);
            // The virtual list can set CDIS_SELECTED for every row during
            // WM_PRINT. Read the actual selection and suppress only the native
            // highlight. This leaves focus, keyboard and accessibility intact.
            auto state = SendMessageW(list, LVM_GETITEMSTATE, draw.dwItemSpec, LVIS_SELECTED);
            draw.uItemState &= ~CDIS_SELECTED;
            if (state & LVIS_SELECTED) {
                row.clrText = colors.on_accent;
                row.clrTextBk = colors.accent;
            } else {
                row.clrText = IsWindowEnabled(list) ? colors.ink : colors.muted;
                row.clrTextBk = draw.dwItemSpec % 2 ? mix(colors.surface, colors.inset, 50) : colors.surface;
            }
        }
        return CDRF_DODEFAULT;
    }
    if (header->hwndFrom != ListView_GetHeader(list))
        return CDRF_DODEFAULT;
    Saved saved(draw.hdc);
    if (draw.dwDrawStage == CDDS_PREPAINT) {
        RECT client{};
        GetClientRect(header->hwndFrom, &client);
        fill(draw.hdc, client, colors.inset);
        return CDRF_NOTIFYITEMDRAW;
    }
    if (draw.dwDrawStage != CDDS_ITEMPREPAINT || draw.dwItemSpec >= widget.columns.size())
        return CDRF_DODEFAULT;
    RECT rect = draw.rc;
    fill(draw.hdc, rect, colors.inset);
    fill(draw.hdc, {rect.right - px(1), rect.top, rect.right, rect.bottom}, colors.edge);
    SelectObject(draw.hdc, typography(style, "label"));
    SetBkMode(draw.hdc, TRANSPARENT);
    SetTextColor(draw.hdc, colors.ink);
    auto heading = wide(widget.columns[draw.dwItemSpec]);
    InflateRect(&rect, -px(6), 0);
    int format = widget.column_formats[draw.dwItemSpec];
    UINT align = format == LVCFMT_CENTER ? DT_CENTER : format == LVCFMT_RIGHT ? DT_RIGHT : DT_LEFT;
    DrawTextW(draw.hdc, heading.c_str(), static_cast<int>(heading.size()), &rect,
              DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | align |
                  (style.rtl ? DT_RTLREADING : 0));
    return CDRF_SKIPDEFAULT;
}

void WindowHost::paintWidget(Widget& widget, HDC dc) {
    Saved state(dc);
    const auto& node = frame->tree.find(widget.key);
    const auto& kind = node.kind;
    auto hwnd = widget.handle;
    RECT rect{};
    GetClientRect(hwnd, &rect);
    int w = rect.right, h = rect.bottom;
    auto c = Paint(node.style, contrast);
    auto bg = widget.paper;
    fill(dc, rect, bg);
    auto face = reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
    SelectObject(dc, face ? face : font);
    SetBkMode(dc, TRANSPARENT);
    auto caption = [&](const std::wstring& text, RECT area, COLORREF color, UINT flags) {
        RECT measured = area;
        flags |= DT_WORDBREAK | DT_EDITCONTROL;
        auto height =
            DrawTextW(dc, text.data(), static_cast<int>(text.size()), &measured, flags | DT_CALCRECT);
        area.top += std::max<LONG>(0, (area.bottom - area.top - height) / 2);
        SetTextColor(dc, color);
        DrawTextW(dc, text.data(), static_cast<int>(text.size()), &area, flags);
    };
    auto symbol = [&](int x, int size, COLORREF ink) {
        auto pen = CreatePen(PS_SOLID, std::max(1, MulDiv(size, 2, 24)), ink);
        if (!pen)
            return;
        auto old = SelectObject(dc, pen);
        int y = (h - size) / 2;
        for (auto line : node.strokes) {
            MoveToEx(dc, x + MulDiv(line[0], size, 24), y + MulDiv(line[1], size, 24), nullptr);
            LineTo(dc, x + MulDiv(line[2], size, 24), y + MulDiv(line[3], size, 24));
        }
        SelectObject(dc, old);
        DeleteObject(pen);
    };
    if (kind == "icon") {
        symbol(0, std::min(w, h), c.tone);
        return;
    }
    if (kind == "divider") {
        int mid = h / 2;
        fill(dc, {0, mid, w, mid + px(1)}, c.edge);
        if (!widget.last.empty()) {
            int half = std::min(w / 2, px(10) + advance(widget.last, face) / 2);
            RECT label{w / 2 - half, 0, w / 2 + half, h};
            fill(dc, label, bg);
            caption(widget.last, label, c.muted, DT_CENTER | DT_NOPREFIX);
        }
        return;
    }
    if (kind == "avatar" || kind == "badge") {
        auto color = kind == "avatar" && !contrast ? c.accent_ink : c.tone;
        auto tint = contrast ? bg : mix(c.surface, color, 11);
        box(dc, rect, tint, contrast ? c.edge : tint, h / 2);
        caption(kind == "avatar" ? wide(node.value) : widget.last, rect, color, DT_CENTER | DT_NOPREFIX);
        return;
    }
    if (kind == "progress") {
        auto value = static_cast<int>(SendMessageW(hwnd, PBM_GETPOS, 0, 0));
        box(dc, rect, c.inset, c.inset, h / 2);
        if (value > 0) {
            rect.right = MulDiv(w, value, 100);
            if (node.style.rtl)
                OffsetRect(&rect, w - rect.right, 0);
            box(dc, rect, c.accent_ink, c.accent_ink, h / 2);
        }
        return;
    }
    bool enabled = IsWindowEnabled(hwnd) != FALSE;
    bool focused = GetFocus() == hwnd || (widget.entry && GetFocus() == widget.entry);
    bool rtl = node.style.rtl;
    int radius = px(std::min(10, node.style.radius));
    if (focused) {
        box(dc, rect, c.accent_ink, c.accent_ink, radius);
        InflateRect(&rect, -px(2), -px(2));
        box(dc, rect, bg, bg, radius);
        InflateRect(&rect, -px(1), -px(1));
    }
    if (kind == "slider") {
        RECT track{}, thumb{};
        SendMessageW(hwnd, TBM_GETCHANNELRECT, 0, reinterpret_cast<LPARAM>(&track));
        SendMessageW(hwnd, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&thumb));
        int pos = (thumb.left + thumb.right) / 2, mid = h / 2, r = px(8);
        auto accent = enabled ? c.accent_ink : c.muted;
        RECT channel{track.left, mid - px(3), track.right, mid + px(3)};
        box(dc, channel, c.edge, c.edge, px(3));
        if (rtl)
            channel.left = pos;
        else
            channel.right = pos;
        box(dc, channel, accent, accent, px(3));
        box(dc, {pos - r, mid - r, pos + r, mid + r}, accent, accent, r);
        return;
    }
    auto text = enabled ? c.ink : c.muted;
    if (widget.part == "choice") {
        auto edge = node.error.empty() ? widget.hot ? c.accent : c.edge : c.critical;
        box(dc, rect, c.surface, edge, radius);
        int x = rtl ? px(18) : w - px(18);
        SetDCPenColor(dc, text);
        MoveToEx(dc, x - px(5), h / 2 - px(2), nullptr);
        LineTo(dc, x, h / 2 + px(3));
        LineTo(dc, x + px(5), h / 2 - px(2));
        if (widget.entry)
            return; // Windows owns the editable child's text and caret.
        rect.left += px(rtl ? 34 : 12);
        rect.right -= px(rtl ? 12 : 34);
        auto index = static_cast<size_t>(SendMessageW(hwnd, CB_GETCURSEL, 0, 0));
        if (index < widget.options.size()) {
            auto value = wide(widget.options[index]);
            SetTextColor(dc, text);
            DrawTextW(dc, value.c_str(), static_cast<int>(value.size()), &rect,
                      DT_SINGLELINE | DT_END_ELLIPSIS | DT_VCENTER | DT_NOPREFIX |
                          (rtl ? DT_RIGHT | DT_RTLREADING : DT_LEFT));
        }
        return;
    }
    auto down = SendMessageW(hwnd, BM_GETSTATE, 0, 0) & BST_PUSHED;
    bool radio = kind == "radioGroup";
    if (node.toggle() || radio || kind == "disclosure") {
        auto checked =
            kind == "disclosure" ? node.checked : SendMessageW(hwnd, BM_GETCHECK, 0, 0) == BST_CHECKED;
        bool toggle = kind == "switch";
        int height = px(toggle ? 24 : 18), width = toggle ? px(42) : height;
        int left = rtl ? w - width - px(6) : px(6);
        RECT mark{left, (h - height) / 2, left + width, (h + height) / 2};
        auto color = enabled ? c.accent : c.muted;
        if (kind == "disclosure")
            caption(checked ? L"−" : L"+", mark, enabled ? c.accent_ink : c.muted, DT_CENTER);
        else if (toggle) {
            auto tint = checked ? color : c.muted;
            box(dc, mark, tint, tint, height / 2);
            auto x = (checked != rtl) ? mark.right - height : mark.left;
            RECT thumb{x + px(4), mark.top + px(4), x + height - px(4), mark.bottom - px(4)};
            auto knob = checked ? c.on_accent : c.canvas;
            box(dc, thumb, knob, knob, height / 2);
        } else {
            box(dc, mark, checked ? color : c.surface, checked ? color : c.muted, radio ? height / 2 : px(4));
            if (checked && radio) {
                InflateRect(&mark, -px(5), -px(5));
                box(dc, mark, c.on_accent, c.on_accent, height / 2);
            } else if (checked)
                caption(L"✓", mark, c.on_accent, DT_CENTER);
        }
        if (rtl)
            rect.right = mark.left - px(10);
        else
            rect.left = mark.right + px(10);
        caption(widget.last, rect, text, (rtl ? DT_RIGHT | DT_RTLREADING : DT_LEFT) | DT_HIDEPREFIX);
        return;
    }
    auto paper = c.surface;
    auto edge = c.edge;
    if (node.variant == "primary" || widget.picked) {
        paper = edge = c.accent;
        text = c.on_accent;
    } else if (node.variant == "danger") {
        paper = edge = c.critical;
        text = rgb(node.style.on_critical);
    } else if (node.variant == "quiet") {
        paper = edge = bg;
        text = c.accent_ink;
    }
    if (!enabled) {
        paper = mix(bg, paper, 38);
        edge = c.edge;
        text = mix(bg, c.ink, 55);
    } else if (widget.hot || down) {
        paper = mix(paper, text, down ? 15 : 7);
        edge = c.accent;
    }
    box(dc, rect, paper, edge, radius);
    bool destination = has(node.properties, "current");
    if (node.calendar.empty())
        InflateRect(&rect, -px(destination ? 12 : 6), 0);
    if (!node.strokes.empty() && w > px(48)) {
        int size = px(19), space = size + px(8);
        int room = std::max(1, static_cast<int>(rect.right - rect.left) - space);
        int half = destination ? 0 : std::max(0, (room - advance(widget.last, face)) / 2);
        if (rtl) {
            symbol(rect.right - half - size, size, text);
            rect.right -= space;
        } else {
            symbol(rect.left + half, size, text);
            rect.left += space;
        }
    }
    auto alignment = !destination ? DT_CENTER : rtl ? DT_RIGHT : DT_LEFT;
    caption(widget.last, rect, text, alignment | DT_HIDEPREFIX | (rtl ? DT_RTLREADING : 0));
}

// Retain the native edit, radio, button and trackbar input machinery.
// Only replace the paint pass. High contrast stays entirely system drawn.
LRESULT CALLBACK WindowHost::skin(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    if (event == WM_NCDESTROY)
        RemoveWindowSubclass(control, skin, id);
    auto host = reinterpret_cast<WindowHost*>(data);
    auto it = host->handles.find(control);
    if (it != host->handles.end() && !host->updating && !host->error) {
        auto& widget = *it->second;
        try {
            if (event == WM_SETCURSOR && widget.button && LOWORD(l) == HTCLIENT && IsWindowEnabled(control)) {
                SetCursor(LoadCursor(nullptr, IDC_HAND));
                return TRUE;
            }
            if (event == WM_SETFOCUS && widget.kind == "slider")
                host->focused(widget);
            auto progress = widget.kind == "progress";
            bool marquee = progress && (GetWindowLongPtrW(control, GWL_STYLE) & PBS_MARQUEE);
            if (!host->contrast && !marquee) {
                if ((event == WM_CTLCOLORLISTBOX || event == WM_CTLCOLOREDIT) && widget.part == "choice") {
                    auto c = Paint(host->frame->tree.find(widget.key).style, false);
                    auto dc = reinterpret_cast<HDC>(w);
                    SetBkColor(dc, c.surface);
                    SetTextColor(dc, c.ink);
                    SetDCBrushColor(dc, c.surface);
                    return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
                }
                if (event == WM_ERASEBKGND)
                    return 1;
                if (event == WM_PRINTCLIENT && w) {
                    host->paintWidget(widget, reinterpret_cast<HDC>(w));
                    return 0;
                }
                if (event == WM_PAINT) {
                    PAINTSTRUCT ps{};
                    auto dc = BeginPaint(control, &ps);
                    try {
                        host->paintWidget(widget, dc);
                    } catch (...) {
                        EndPaint(control, &ps);
                        throw;
                    }
                    EndPaint(control, &ps);
                    return 0;
                }
                if (event == WM_MOUSEMOVE && !widget.hot) {
                    widget.hot = true;
                    TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, control, 0};
                    TrackMouseEvent(&tracking);
                    InvalidateRect(control, nullptr, FALSE);
                }
                if (event == WM_MOUSELEAVE) {
                    widget.hot = false;
                    InvalidateRect(control, nullptr, FALSE);
                }
                if (event == WM_SETFOCUS || event == WM_KILLFOCUS || event == BM_SETSTATE ||
                    event == BM_SETCHECK || event == WM_ENABLE || event == WM_LBUTTONUP)
                    InvalidateRect(control, nullptr, FALSE);
            }
        } catch (...) {
            host->error = std::current_exception();
            return 0;
        }
    }
    return DefSubclassProc(control, event, w, l);
}
} // namespace hap::rt::lib::ui::win
