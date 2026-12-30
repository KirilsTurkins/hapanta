#include "standard/desktop/native_ui.hpp"

namespace hap::rt::lib::ui::win {
HFONT WindowHost::face(const Node& n, std::string_view part) const {
    return typography(n.style, n.font_role(part));
}
int WindowHost::measure(const std::wstring& data, int width, HFONT type) const {
    auto dc = GetDC(window);
    auto old = SelectObject(dc, type);
    RECT bounds{0, 0, std::max(1, width), 0};
    auto height = DrawTextW(dc, data.data(), static_cast<int>(data.size()), &bounds,
                            DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
    SelectObject(dc, old);
    ReleaseDC(window, dc);
    return std::max(height + px(3), px(18));
}
int WindowHost::advance(const std::wstring& data, HFONT type) const {
    auto dc = GetDC(window);
    auto old = SelectObject(dc, type ? type : font);
    SIZE size{};
    GetTextExtentPoint32W(dc, data.data(), static_cast<int>(data.size()), &size);
    SelectObject(dc, old);
    ReleaseDC(window, dc);
    return size.cx;
}
int WindowHost::preferred(const Node& n, int limit) const {
    auto& kind = n.kind;
    if ((kind == "style" || kind == "theme" || kind == "enabled") && n.children.size() == 1)
        return preferred(n.children[0], limit);
    if (kind == "flow" && !n.children.empty()) {
        int total = 0;
        for (auto& child : n.children) {
            total += preferred(child, limit);
            if (total >= limit)
                return limit;
            total += px(n.style.gap);
        }
        return total - px(n.style.gap);
    }
    if (kind == "avatar" || kind == "space" || (kind == "icon" && !n.strokes.empty()))
        return std::min(limit, px(n.size));
    if (kind == "text" || kind == "heading" || kind == "live" || kind == "badge" || kind == "button" ||
        kind == "link" || n.toggle()) {
        auto word = machine.caption(n);
        auto pad = n.toggle() ? 64 : kind == "badge" ? 22 : kind == "button" || kind == "link" ? 36 : 3;
        if (!n.strokes.empty())
            pad += 27;
        return std::min(limit, advance(wide(word), face(n, "label")) + px(pad));
    }
    return limit;
}
Widget& WindowHost::control(const Node& node, std::string part, LPCWSTR klass, DWORD style,
                            const std::string& content, int x, int y, int width, int height, DWORD ex) {
    auto identity = node.key + "|" + node.kind + "|" + part;
    seen.insert(identity);
    auto& widget = children[identity];
    auto raw = wide(content);
    auto fresh = !widget.handle;
    if (node.kind == "textArea" && part == "edit") {
        std::wstring lines;
        for (auto c : raw) {
            if (c == L'\n' && (lines.empty() || lines.back() != L'\r'))
                lines += L'\r';
            lines += c;
        }
        raw = std::move(lines);
    }
    if (node.style.rtl)
        ex |= WS_EX_RTLREADING;
    if (node.style.rtl && part == "edit")
        ex |= WS_EX_RIGHT;
    if (node.style.rtl && part == "rows")
        ex |= WS_EX_LAYOUTRTL;
    Paint c(node.style, contrast);
    widget.paper = (part == "edit" || (part == "choice" && node.suggests())) ? c.surface : background;
    widget.ink = part == "hint" ? c.muted : c.tone;
    if (fresh) {
        widget.key = node.key;
        widget.kind = node.kind;
        widget.command = (style & WS_TABSTOP) ? part : "";
        widget.part = part;
        widget.handle = CreateWindowExW(ex, klass, raw.c_str(), style | WS_CHILD | WS_VISIBLE, x, y, width,
                                        height, window, nullptr, GetModuleHandleW(nullptr), nullptr);
        require(widget.handle, "could not create " + node.kind + " control");
        handles[widget.handle] = &widget;
        widget.button = std::wstring_view(klass) == L"BUTTON" && part != "divide";
        if (part == "slider" || part == "progress" || part == "choice" || widget.button)
            require(SetWindowSubclass(widget.handle, skin, 4, reinterpret_cast<DWORD_PTR>(this)) != FALSE,
                    "cannot install control paint handler");
        if (part == "rows")
            require(SetWindowSubclass(widget.handle, navigate, 3, reinterpret_cast<DWORD_PTR>(this)) != FALSE,
                    "cannot install row navigation");
        if (part == "divide")
            require(SetWindowSubclass(widget.handle, divider, 2, reinterpret_cast<DWORD_PTR>(this)) != FALSE,
                    "cannot install split input");
        if (part == "choice" && node.suggests()) {
            COMBOBOXINFO info{sizeof(COMBOBOXINFO)};
            require(GetComboBoxInfo(widget.handle, &info) && info.hwndItem, "no editable combo field");
            widget.entry = info.hwndItem;
            handles[widget.entry] = &widget;
        }
        if (part == "edit" || widget.entry) {
            auto editor = widget.entry ? widget.entry : widget.handle;
            SendMessageW(editor, EM_SETLIMITTEXT, 65536, 0);
            require(SetWindowSubclass(editor, edit, 1, reinterpret_cast<DWORD_PTR>(this)) != FALSE,
                    "cannot install text input handler");
        }
    }
    auto hwnd = widget.handle;
    auto direction = [&](HWND target, LONG_PTR mask) {
        auto before = GetWindowLongPtrW(target, GWL_EXSTYLE);
        auto after = (before & ~mask) | (ex & mask);
        if (after != before)
            SetWindowLongPtrW(target, GWL_EXSTYLE, after);
    };
    if (!fresh) {
        direction(hwnd, WS_EX_RTLREADING | WS_EX_RIGHT | WS_EX_LAYOUTRTL);
        if (part == "label" || part == "heading" || part == "hint") {
            auto current = GetWindowLongPtrW(hwnd, GWL_STYLE);
            SetWindowLongPtrW(hwnd, GWL_STYLE, (current & ~LONG_PTR(SS_TYPEMASK)) | (style & SS_TYPEMASK));
        }
    }
    if (part == "edit") {
        bool locked = (GetWindowLongPtrW(hwnd, GWL_STYLE) & ES_READONLY) != 0;
        if (locked != node.read_only)
            SendMessageW(hwnd, EM_SETREADONLY, node.read_only, 0);
        if (node.kind == "textField" &&
            (SendMessageW(hwnd, EM_GETPASSWORDCHAR, 0, 0) != 0) != node.masked()) {
            SendMessageW(hwnd, EM_SETPASSWORDCHAR, node.masked() ? 0x25cf : 0, 0);
            SendMessageW(hwnd, EM_EMPTYUNDOBUFFER, 0, 0);
        }
        // The system cue uses one global colour. High contrast keeps the
        // native cue, themed editors draw using their muted text colour.
        auto hint = wide(node.placeholder);
        if (fresh || hint != widget.placeholder || widget.system_hint != contrast) {
            widget.placeholder = std::move(hint);
            widget.system_hint = contrast;
            SendMessageW(hwnd, EM_SETCUEBANNER, TRUE,
                         reinterpret_cast<LPARAM>(contrast ? widget.placeholder.c_str() : L""));
        }
        if (!fresh && !widget.composing && raw != widget.last && contents(hwnd) != raw) {
            DWORD start{}, end{};
            SendMessageW(hwnd, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
            SetWindowTextW(hwnd, raw.c_str());
            SendMessageW(hwnd, EM_SETSEL, start, end);
        }
    } else if (!fresh && widget.last != raw && part != "rows" && part != "choice") {
        SetWindowTextW(hwnd, raw.c_str());
        if (node.kind == "live")
            NotifyWinEvent(EVENT_OBJECT_LIVEREGIONCHANGED, hwnd, OBJID_CLIENT, CHILDID_SELF);
    }
    widget.last = std::move(raw);
    SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(face(node, part)), FALSE);
    if (widget.generation != generation)
        describe(widget, node, part);
    EnableWindow(hwnd, node.available(part));
    widget.ancestors = layers;
    placements.push_back({&widget, x, y, std::max(1, width), height});
    if (part == "rows") {
        // The list and its separate header window must mirror together,
        // including a direction change on an existing control.
        if (auto header = ListView_GetHeader(hwnd))
            direction(header, WS_EX_LAYOUTRTL);
        ListView_SetBkColor(hwnd, c.surface);
        ListView_SetTextBkColor(hwnd, c.surface);
        ListView_SetTextColor(hwnd, c.ink);
        table(widget, node);
    }
    if (part == "slider") {
        auto ticks = (node.maximum - node.minimum) / node.step;
        auto tick = (node.position - node.minimum) / node.step;
        SendMessageW(hwnd, TBM_SETRANGEMIN, FALSE, 0);
        SendMessageW(hwnd, TBM_SETRANGEMAX, FALSE, ticks);
        SendMessageW(hwnd, TBM_SETPAGESIZE, 0, std::max(1, ticks / 10));
        SendMessageW(hwnd, TBM_SETPOS, TRUE, node.style.rtl ? ticks - tick : tick);
    }
    if (part == "choice") {
        Strings labels;
        int selected = -1;
        for (auto& choice : node.options) {
            if (choice.selected)
                selected = static_cast<int>(labels.size());
            labels.push_back(choice.label);
        }
        bool replaced = widget.options != labels;
        DWORD start{}, end{};
        if (widget.entry)
            SendMessageW(widget.entry, EM_GETSEL, reinterpret_cast<WPARAM>(&start),
                         reinterpret_cast<LPARAM>(&end));
        if (replaced) {
            SendMessageW(hwnd, CB_RESETCONTENT, 0, 0);
            for (auto& label : labels) {
                auto name = wide(label);
                SendMessageW(hwnd, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
            }
            widget.options = labels;
        }
        if (!widget.entry) {
            SendMessageW(hwnd, CB_SETCURSEL, static_cast<WPARAM>(selected), 0);
        } else {
            // Preserve a free-form draft and caret when the list is replaced.
            auto value = wide(node.value);
            if (!widget.composing && (replaced || contents(widget.entry) != value)) {
                SetWindowTextW(widget.entry, value.c_str());
                SendMessageW(widget.entry, EM_SETSEL, start, end);
            }
            widget.last = std::move(value);
            widget.placeholder = wide(node.placeholder);
            SendMessageW(widget.entry, EM_SETCUEBANNER, TRUE,
                         reinterpret_cast<LPARAM>(contrast ? widget.placeholder.c_str() : L""));
        }
    }
    if (node.toggle() && part == "press")
        SendMessageW(hwnd, BM_SETCHECK, node.checked ? BST_CHECKED : BST_UNCHECKED, 0);
    if (part == "progress") {
        bool animate = node.value.empty() && motion && !node.style.reduced;
        auto original = GetWindowLongPtrW(hwnd, GWL_STYLE);
        auto current = animate ? original | PBS_MARQUEE : original & ~LONG_PTR(PBS_MARQUEE);
        if (current != original)
            SetWindowLongPtrW(hwnd, GWL_STYLE, current);
        SendMessageW(hwnd, PBM_SETMARQUEE, animate, 60);
        if (!node.value.empty())
            SendMessageW(hwnd, PBM_SETPOS, static_cast<WPARAM>(std::stoi(node.value)), 0);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    widget.generation = generation;
    return widget;
}
int WindowHost::place(const Node& n, int x, int y, int width) {
    auto& kind = n.kind;
    if (kind == "space")
        return px(n.size);
    if (kind == "container" && width > px(n.size)) {
        x += (width - px(n.size)) / 2;
        width = px(n.size);
    }
    bool card = kind == "card" || kind == "dialog" || kind == "panel" || kind == "callout";
    bool colored = (kind == "theme" || kind == "style") &&
                   (has(n.properties, "mode") ||
                    (has(n.properties, "palette") && has(field(n.properties, "palette"), "canvas")));
    auto outer = background;
    auto layer = surfaces.size();
    if (colored || card) {
        auto c = Paint(n.style, contrast);
        background = colored ? c.canvas : n.variant == "filled" ? c.inset : c.surface;
        if (kind == "callout" && !contrast)
            background = mix(background, c.tone, 7);
        auto edge = colored || n.variant == "filled" ? background : c.edge;
        surface({x, y, x + width, y}, background, edge, card ? px(n.style.radius) : 0);
        surfaces[layer].raised = n.variant == "raised" || kind == "dialog";
        if (kind == "callout")
            surfaces[layer].stripe = c.tone;
    }
    int pad = card && kind != "card" ? px(16) : px(n.padding);
    int gutter = std::min(pad, std::max(0, (width - px(36)) / 2));
    int height = 2 * pad + layout(n, x + gutter, y + pad, std::max(1, width - 2 * gutter));
    if (colored || card)
        surfaces[layer].bounds.bottom = y + height;
    background = outer;
    return height;
}

int WindowHost::layout(const Node& n, int x, int y, int width) {
    const auto& kind = n.kind;
    const auto gap = px(n.style.gap);
    const auto line = px(n.style.density == "compact" ? 34 : n.style.density == "spacious" ? 50 : 42);
    int h = 0;
    auto label = [&](const std::string& s, std::string part = "label") {
        int size = measure(wide(s), width, face(n, part));
        auto align = n.style.align == "center"                 ? SS_CENTER
                     : (n.style.align == "end") != n.style.rtl ? SS_RIGHT
                                                               : SS_LEFT;
        control(n, part, L"STATIC", align | SS_NOPREFIX, s, x, y + h, width, size);
        h += size;
    };
    auto literal = [](const std::string& text) {
        std::string data;
        for (auto c : text) {
            if (c == '&')
                data += '&';
            data += c;
        }
        return data;
    };
    auto options = [&]() {
        int used = 0, tallest = 0;
        bool first = true;
        bool radio = kind == "radioGroup";
        for (auto& option : n.options) {
            int w = radio ? width : std::min(width, px(34) + advance(wide(option.label), face(n, "option")));
            int height = std::max(
                radio ? px(33) : line,
                measure(wide(option.label), std::max(px(16), w - px(32)), face(n, "option")) + px(8));
            if (used && used + w > width) {
                h += tallest + px(5);
                tallest = used = 0;
            }
            int at = n.style.rtl ? width - used - w : used;
            DWORD style = WS_TABSTOP | BS_RADIOBUTTON | BS_NOTIFY | BS_MULTILINE;
            if (first)
                style |= WS_GROUP;
            if (!radio)
                style |= BS_PUSHLIKE;
            auto& item = control(n, "option:" + option.key, L"BUTTON", style, literal(option.label), x + at,
                                 y + h, w, height);
            item.command = option.key;
            item.picked = option.selected;
            auto current = GetWindowLongPtrW(item.handle, GWL_STYLE);
            auto next = current & ~(LONG_PTR(WS_TABSTOP) | WS_GROUP);
            if (first)
                next |= WS_GROUP;
            if (option.selected || (first && n.value.empty()))
                next |= WS_TABSTOP;
            SetWindowLongPtrW(item.handle, GWL_STYLE, next);
            SendMessageW(item.handle, BM_SETCHECK, option.selected ? BST_CHECKED : BST_UNCHECKED, 0);
            used += w + px(5);
            tallest = std::max(tallest, height);
            first = false;
        }
        h += tallest;
    };
    constexpr DWORD button = WS_TABSTOP | BS_PUSHBUTTON | BS_NOTIFY | BS_MULTILINE;
    if (kind == "text" || kind == "heading" || kind == "live")
        label(n.label);
    else if (kind == "avatar" || kind == "badge" || kind == "divider" ||
             (kind == "icon" && !n.strokes.empty())) {
        int w = kind == "divider" ? width : preferred(n, width);
        int start = n.style.align == "center"                 ? (width - w) / 2
                    : (n.style.align == "end") != n.style.rtl ? width - w
                                                              : 0;
        h = (kind == "avatar" || kind == "icon") ? w
            : n.label.empty()                    ? px(1)
                              : measure(wide(n.label), std::max(1, w - px(18)), face(n, "mark")) + px(6);
        control(n, "mark", L"STATIC", SS_OWNERDRAW, n.label, x + start, y, w, h);
    } else if (kind == "scroll")
        return pane(n, x, y, width);
    else if (kind == "split")
        return split(n, x, y, width);
    else if (kind == "button" || kind == "link" || n.toggle()) {
        auto style = n.toggle() ? WS_TABSTOP | BS_AUTOCHECKBOX | BS_NOTIFY | BS_MULTILINE : button;
        auto caption = machine.caption(n);
        // Seven calendar cells share the available width. Their labels
        // are one or two digits, without the margins of a command button.
        int inset = !n.calendar.empty() ? 0 : n.toggle() ? 64 : !n.strokes.empty() ? 59 : 32;
        auto size = measure(wide(caption), std::max(px(20), width - px(inset)), face(n, "press"));
        h = std::max(line, size + px(10));
        if (!n.calendar.empty())
            style = WS_TABSTOP | BS_PUSHLIKE | BS_RADIOBUTTON | BS_NOTIFY;
        auto& item = control(n, "press", L"BUTTON", style, literal(caption), x, y, width, h);
        if (!n.calendar.empty()) {
            auto state = GetWindowLongPtrW(item.handle, GWL_STYLE);
            SetWindowLongPtrW(item.handle, GWL_STYLE,
                              n.checked ? state | WS_TABSTOP : state & ~LONG_PTR(WS_TABSTOP));
            SendMessageW(item.handle, BM_SETCHECK, n.checked ? BST_CHECKED : BST_UNCHECKED, 0);
        }
    } else if (kind == "counter") {
        auto key = std::min(px(64), width / 3);
        auto middle = std::max(1, width - 2 * key - px(8));
        std::string summary = n.label + "  " + n.value;
        h = std::max(line, measure(wide(summary), middle, face(n, "value")) + px(8));
        control(n, "down", L"BUTTON", button, "−", x, y, key, h);
        control(n, "value", L"STATIC", SS_CENTER | SS_CENTERIMAGE | SS_NOPREFIX, summary, x + key + px(4), y,
                middle, h);
        control(n, "up", L"BUTTON", button, "+", x + width - key, y, key, h);
    } else if (n.field()) {
        label(kind == "slider" && boolean(option(n.properties, "showValue", flag(true)))
                  ? n.label + "   " + n.value
                  : n.label);
        h += px(5);
        if (kind == "select" || n.suggests()) {
            int height = std::max(line, measure(L"Ag", width, face(n, "choice")) + px(12));
            DWORD style = n.suggests() ? (CBS_DROPDOWN | CBS_AUTOHSCROLL) : CBS_DROPDOWNLIST;
            control(n, "choice", L"COMBOBOX", WS_TABSTOP | style | WS_VSCROLL, "", x, y + h, width, height);
            h += height;
        } else if (n.choices())
            options();
        else if (kind == "slider") {
            control(n, "slider", TRACKBAR_CLASSW, WS_TABSTOP | TBS_HORZ | TBS_NOTICKS, n.label, x, y + h,
                    width, px(34));
            h += px(34);
        } else {
            auto c = Paint(n.style, contrast);
            bool multi = kind == "textArea";
            int textHeight = measure(L"Ag", width, face(n, "edit"));
            int size = multi ? n.size * textHeight + px(18) : std::max(line, textHeight + px(10));
            DWORD style =
                WS_TABSTOP | ES_LEFT |
                (multi ? WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN : ES_AUTOHSCROLL);
            if (n.masked())
                style |= ES_PASSWORD;
            if (n.read_only)
                style |= ES_READONLY;
            int inset = multi ? px(9) : (size - textHeight) / 2;
            auto layer = surface({x, y + h, x + width, y + h + size}, c.surface,
                                 n.error.empty() ? c.edge : c.critical, px(std::min(10, n.style.radius)));
            int pad = std::min(width / 4, px(12));
            auto& edit = control(n, "edit", L"EDIT", style, n.value, x + pad, y + h + inset, width - 2 * pad,
                                 size - 2 * inset);
            surfaces[layer].editor = edit.handle;
            surfaces[layer].accent = c.accent_ink;
            h += size;
        }
    } else if (kind == "progress") {
        label(machine.caption(n));
        h += px(6);
        control(n, "progress", PROGRESS_CLASSW, n.value.empty() ? PBS_MARQUEE : PBS_SMOOTH, n.label, x, y + h,
                width, px(10));
        h += px(10);
    } else if (kind == "sparkline") {
        h = px(n.size);
        control(n, "plot", L"STATIC", SS_OWNERDRAW, n.label, x, y, width, h);
    } else if (n.rows) {
        label(n.label, "heading");
        h += px(6);
        if (n.plot) {
            control(n, "plot", L"STATIC", SS_OWNERDRAW, n.plot->summary, x, y + h, width, px(240));
            h += px(246);
            label(n.plot->summary, "hint");
            h += px(6);
        }
        // The native row pitch follows WM_SETFONT. Leave space for the
        // header and a horizontal scrollbar even on short pages.
        int pitch = std::max(px(25), measure(L"Ag", px(96), face(n, "rows")) + px(4));
        int size = px(25) + pitch * (1 + static_cast<int>(std::min<size_t>(n.rows->count, 10)));
        Paint c(n.style, contrast);
        auto inset = px(2);
        surface({x, y + h, x + width, y + h + size}, c.surface, c.edge, inset);
        control(n, "rows", WC_LISTVIEWW,
                WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA | LVS_SINGLESEL | LVS_SHOWSELALWAYS, n.label,
                x + inset, y + h + inset, width - 2 * inset, size - 2 * inset);
        h += size;
    } else if (kind == "image" || kind == "icon") {
        auto pixels = field(n.properties, "pixels");
        h = std::min(px(350), static_cast<int>(pixels.shape[0].length));
        control(n, "graphic", L"STATIC", SS_OWNERDRAW, n.label, x, y, width, h);
    } else {
        if (kind == "disclosure") {
            h = std::max(line,
                         px(10) + measure(wide(n.label), std::max(1, width - px(42)), face(n, "press")));
            control(n, "press", L"BUTTON", button, literal(n.label), x, y, width, h);
            if (n.checked)
                h += gap;
        } else if (!n.label.empty()) {
            bool title = kind == "panel" || kind == "dialog" || kind == "card";
            label(n.label, title ? "heading" : "label");
            h += gap;
        }
        if (kind == "tabs") {
            options();
            h += gap;
        }
        int count = static_cast<int>(n.children.size());
        if (kind == "stack") {
            int height = 0;
            for (auto i = n.children.rbegin(); i != n.children.rend(); ++i)
                height = std::max(height, place(*i, x, y + h, width));
            return h + height;
        }
        if (kind == "flow" || kind == "breadcrumbs") {
            std::vector<int> widths;
            for (auto& child : n.children)
                widths.push_back(preferred(child, width));
            for (int first = 0; first < count;) {
                int end = first + 1, total = widths[first];
                while (end < count && total + gap + widths[end] <= width)
                    total += gap + widths[end++];
                auto space = width - total;
                int at = n.style.justify == "center" ? space / 2 : n.style.justify == "end" ? space : 0;
                int tallest = 0;
                struct Part {
                    size_t first, layer;
                    int height;
                };
                std::vector<Part> parts;
                for (int i = first; i < end; ++i) {
                    int w = widths[i], shift = 0;
                    if (n.style.justify == "between" && end - first > 1)
                        shift = MulDiv(space, i - first, end - first - 1);
                    int left = n.style.rtl ? width - at - w - shift : at + shift;
                    Part part{placements.size(), surfaces.size(), place(n.children[i], x + left, y + h, w)};
                    tallest = std::max(tallest, part.height);
                    parts.push_back(part);
                    at += w + gap;
                }
                // Centre the controls in each wrapped line after measuring
                // its tallest child, before moving any window handles.
                size_t last = placements.size(), layer = surfaces.size();
                for (auto i = parts.rbegin(); i != parts.rend(); ++i) {
                    int shift = (tallest - i->height) / 2;
                    while (last > i->first)
                        placements[--last].y += shift;
                    while (layer > i->layer)
                        OffsetRect(&surfaces[--layer].bounds, 0, shift);
                }
                h += tallest + (end < count ? gap : 0);
                first = end;
            }
            return h;
        }
        int columns = kind == "weeks" ? 7 : 1;
        if (kind == "tiles" && count) {
            int fit = (width + gap) / (px(n.minimum) + gap);
            columns = std::min({n.columns, count, std::max(1, fit)});
        }
        bool across = kind == "row" || kind == "toolbar" || kind == "menu";
        auto required = n.stops.empty() ? count * px(84) : px(n.minimum);
        if (count && across && width >= required + (count - 1) * gap)
            columns = count;
        int available = width - (columns - 1) * gap;
        for (int i = 0; i < count; i += columns) {
            int tallest = 0;
            std::vector<size_t> cards;
            for (int j = 0; j < columns && i + j < count; ++j) {
                auto& child = n.children[static_cast<size_t>(i + j)];
                auto boundary = [&](int k) {
                    if (columns == 1 || n.stops.empty())
                        return MulDiv(available, k, columns);
                    return MulDiv(available, n.stops[k], n.stops.back());
                };
                auto first = boundary(j);
                auto last = boundary(j + 1);
                auto each = last - first;
                auto start = first + j * gap;
                if (n.style.rtl)
                    start = width - start - each;
                if (columns > 1 && child.kind == "card")
                    cards.push_back(surfaces.size());
                tallest = std::max(tallest, place(child, x + start, y + h, each));
            }
            h += tallest;
            for (auto card : cards)
                surfaces[card].bounds.bottom = y + h;
            if (i + columns < count)
                h += gap;
        }
    }
    if ((n.field() || n.picker()) && !n.hint.empty()) {
        h += px(4);
        label(n.hint, "hint");
    }
    return h;
}
void WindowHost::arrange(bool settling) {
    if (updating || !window)
        return;
    updating = true;
    struct Reset {
        bool& slot;
        ~Reset() {
            slot = false;
        }
    } reset{updating};
    RECT r{};
    GetClientRect(window, &r);
    viewport = r.bottom;
    auto margin = px(20);
    auto width = std::max(px(140), static_cast<int>(r.right) - 2 * margin);
    const auto& content = frame->tree.visible();
    bool modal = !frame->tree.modal.empty();
    int left = margin;
    if (modal) {
        int dialog = std::min(width, px(content.size));
        left += (width - dialog) / 2;
        width = dialog;
    }
    auto show = [&](int top) {
        placements.clear();
        repeat_layout = false;
        layers.clear();
        seen.clear();
        surfaces.clear();
        background = Paint(content.style, contrast).canvas;
        extent = 2 * margin + place(content, left, margin + top - offset, width);
    };
    show(0);
    auto top = modal ? std::max(0, (viewport - extent) / 2) : 0;
    auto new_offset = std::max(0, std::min(offset, extent - viewport));
    if (top || new_offset != offset || repeat_layout) {
        offset = new_offset;
        show(top);
    }
    HWND previous = nullptr;
    for (auto& pos : placements) {
        auto& widget = *pos.widget;
        auto hwnd = widget.handle;
        // A combo's window height includes its popup. WM_SIZE can reset the
        // selection height, so size the visible field after laying out the popup.
        bool choice = widget.part == "choice";
        SetWindowPos(hwnd, previous ? previous : HWND_TOP, pos.x, pos.y, pos.width,
                     choice ? px(240) : pos.height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (choice) {
            SendMessageW(hwnd, CB_SETITEMHEIGHT, 0, pos.height - px(6));
            SendMessageW(hwnd, CB_SETITEMHEIGHT, WPARAM(-1), pos.height - px(6));
            if (widget.entry) {
                const auto& node = frame->tree.find(widget.key);
                auto text = measure(L"Ag", pos.width, face(node, "edit"));
                SetWindowPos(widget.entry, nullptr, px(node.style.rtl ? 34 : 12), (pos.height - text) / 2,
                             std::max(1, pos.width - px(46)), text, SWP_NOZORDER | SWP_NOACTIVATE);
            }
        }
        previous = hwnd;
        clip(widget);
        if (widget.part == "edit" && widget.kind == "textArea") {
            auto lines = SendMessageW(hwnd, EM_GETLINECOUNT, 0, 0);
            ShowScrollBar(hwnd, SB_VERT, lines > frame->tree.find(widget.key).size);
        }
        if (widget.part == "rows" && !widget.columns.empty()) {
            RECT client{};
            GetClientRect(hwnd, &client);
            auto& node = frame->tree.find(widget.key);
            auto header = typography(node.style, "label");
            if (client.right != widget.table_width || header != widget.table_font) {
                widget.table_width = client.right;
                widget.table_font = header;
                int n = static_cast<int>(widget.columns.size());
                auto label = [&](int i) {
                    return std::min(px(420), px(22) + advance(wide(widget.columns[i]), header));
                };
                if (widget.column_plan.kind == Kind::unit) {
                    for (int i = 0; i < n; ++i) {
                        int fit = MulDiv(client.right, i + 1, n) - MulDiv(client.right, i, n);
                        ListView_SetColumnWidth(hwnd, i, std::max({px(88), fit, label(i)}));
                    }
                } else {
                    // Measure the native header once per layout change. Hapanta
                    // fits the entire vector without reading any virtual rows.
                    Cells labels;
                    for (int i = 0; i < n; ++i)
                        labels.push_back(integer(label(i)));
                    auto metrics = record(
                        {{"labels", list(labels)}, {"dpi", natural(dpi)}, {"width", integer(client.right)}});
                    auto widths = apply(field(node.properties, "fitColumns"), metrics, frame->tree.site);
                    vector_data(widths);
                    require(widths.size() == widget.columns.size(), "invalid native column count");
                    for (int i = 0; i < n; ++i) {
                        auto cx = count(cell(widths, i));
                        require(cx > 0 && cx <= 65535, "invalid native column width");
                        ListView_SetColumnWidth(hwnd, i, static_cast<int>(cx));
                    }
                }
            }
        }
    }
    for (auto it = children.begin(); it != children.end();) {
        if (seen.contains(it->first)) {
            ++it;
            continue;
        }
        auto hwnd = it->second.handle;
        // A modal gets its own scroll range. Preserve the underlying controls
        // (including edit selection/undo) while excluding them from traversal.
        auto& control = it->second;
        if (modal && frame->tree.contains(control.key) &&
            frame->tree.find(control.key).kind == control.kind && !frame->tree.find(control.key).enabled) {
            EnableWindow(hwnd, FALSE);
            ShowWindow(hwnd, SW_HIDE);
            ++it;
            continue;
        }
        release(it->second);
        if (control.entry)
            handles.erase(control.entry);
        handles.erase(hwnd);
        DestroyWindow(hwnd);
        it = children.erase(it);
    }
    auto stale = [&](const auto& p) {
        return p.second.generation != generation && (!modal || !frame->tree.contains(p.first));
    };
    std::erase_if(splits, stale);
    std::erase_if(viewports, stale);
    SCROLLINFO info{sizeof(info),
                    SIF_RANGE | SIF_PAGE | SIF_POS,
                    0,
                    std::max(0, extent - 1),
                    static_cast<UINT>(std::max(0, viewport)),
                    offset,
                    0};
    SetScrollInfo(window, SB_VERT, &info, TRUE);
    // Adding or removing the outer scrollbar changes the available width.
    // Reconcile once, including a reflow that changes the row count.
    RECT final_area{};
    GetClientRect(window, &final_area);
    if (!settling && final_area.right != r.right) {
        updating = false;
        arrange(true);
        return;
    }
    InvalidateRect(window, nullptr, TRUE);
}
void WindowHost::scroll(int value) {
    auto next = std::max(0, std::min(value, extent - viewport));
    if (next != offset) {
        offset = next;
        arrange();
    }
}
} // namespace hap::rt::lib::ui::win
