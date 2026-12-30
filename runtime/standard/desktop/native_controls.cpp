#include "standard/desktop/native_ui.hpp"

namespace hap::rt::lib::ui::win {
std::wstring contents(HWND control) {
    auto length = GetWindowTextLengthW(control);
    require(length >= 0 && length <= 131072, "control text outside limit");
    std::wstring result(static_cast<size_t>(length) + 1, 0);
    auto copied = GetWindowTextW(control, result.data(), length + 1);
    result.resize(static_cast<size_t>(copied));
    return result;
}
namespace {
void show_selection(HWND list, const RowSource& source) {
    LVITEMW item{};
    item.stateMask = LVIS_SELECTED;
    SendMessageW(list, LVM_SETITEMSTATE, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&item));
    item.state = LVIS_SELECTED;
    for (auto index : source.selected_rows)
        SendMessageW(list, LVM_SETITEMSTATE, index, reinterpret_cast<LPARAM>(&item));
}
std::string edit_text(const Widget& widget) {
    auto raw = contents(widget.entry ? widget.entry : widget.handle);
    if (widget.kind == "textArea")
        std::erase(raw, L'\r');
    return narrow(raw);
}
} // namespace
void WindowHost::send(Widget& widget, std::string action, V data) {
    if (!updating && IsWindowEnabled(widget.handle))
        queue.push_back({frame, widget.key, std::move(action), std::move(data)});
}
void WindowHost::focused(Widget& widget) {
    auto& node = frame->tree.find(widget.key);
    if (!node.focusable() || !node.enabled)
        return;
    machine.focus(frame, widget.key);
    reveal(widget);
}
void WindowHost::submit(Widget& widget) {
    if (widget.composing)
        return;
    auto& node = frame->tree.find(widget.key);
    if (!has(node.properties, "commit"))
        return;
    auto raw = contents(widget.entry ? widget.entry : widget.handle);
    if (raw != widget.last || widget.kind == "numberField" || widget.kind == "dateField")
        send(widget, "commit", text(edit_text(widget)));
}
LRESULT CALLBACK WindowHost::edit(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    auto host = reinterpret_cast<WindowHost*>(data);
    auto it = host->handles.find(control);
    if (it != host->handles.end() && !host->updating) {
        try {
            auto& field = *it->second;
            if ((event == WM_PAINT || (event == WM_PRINTCLIENT && w)) && !host->contrast &&
                !field.placeholder.empty() && !field.composing && GetFocus() != control &&
                GetWindowTextLengthW(control) == 0) {
                auto result = DefSubclassProc(control, event, w, l);
                const auto& node = host->frame->tree.find(field.key);
                auto dc = w ? reinterpret_cast<HDC>(w) : GetDC(control);
                if (dc) {
                    int saved = SaveDC(dc);
                    RECT rect{};
                    SendMessageW(control, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&rect));
                    SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0)));
                    SetTextColor(dc, Paint(node.style, false).muted);
                    SetBkMode(dc, TRANSPARENT);
                    DrawTextW(
                        dc, field.placeholder.c_str(), static_cast<int>(field.placeholder.size()), &rect,
                        DT_NOPREFIX | (node.style.rtl ? DT_RIGHT | DT_RTLREADING : DT_LEFT) |
                            (field.kind == "textArea" ? DT_WORDBREAK : DT_SINGLELINE | DT_END_ELLIPSIS));
                    RestoreDC(dc, saved);
                    if (!w)
                        ReleaseDC(control, dc);
                }
                return result;
            }
            if (event == WM_GETDLGCODE && w == VK_RETURN)
                return DLGC_WANTALLKEYS;
            if (event == WM_IME_STARTCOMPOSITION)
                field.composing = true;
            if (event == WM_IME_ENDCOMPOSITION) {
                auto result = DefSubclassProc(control, event, w, l);
                field.composing = false;
                host->command(field, EN_CHANGE);
                return result;
            }
            if (event == WM_SETFOCUS || event == WM_KILLFOCUS) {
                InvalidateRect(host->window, nullptr, TRUE);
                if (!field.placeholder.empty())
                    InvalidateRect(control, nullptr, TRUE);
            }
            if (field.entry && SendMessageW(field.handle, CB_GETDROPPEDSTATE, 0, 0) &&
                (event == WM_KEYDOWN || event == WM_CHAR) && w == VK_RETURN)
                return DefSubclassProc(control, event, w, l);
            if (field.kind == "textArea" && (event == WM_KEYDOWN || event == WM_CHAR) && w == VK_RETURN)
                return DefSubclassProc(control, event, w, l);
            if (event == WM_KEYDOWN && w == VK_RETURN && !field.composing) {
                host->submit(field);
                return 0;
            }
            if (event == WM_CHAR && w == VK_RETURN)
                return 0;
        } catch (...) {
            host->error = std::current_exception();
            return 0;
        }
    }
    if (event == WM_NCDESTROY)
        RemoveWindowSubclass(control, edit, id);
    return DefSubclassProc(control, event, w, l);
}
void WindowHost::command(Widget& widget, unsigned code) {
    auto& kind = widget.kind;
    if (widget.command.empty())
        return;
    if (widget.part == "divide") {
        if (code == BN_SETFOCUS)
            focused(widget);
        return;
    }
    if (widget.part == "edit" && frame->tree.find(widget.key).editor()) {
        if (code == EN_SETFOCUS)
            focused(widget);
        if (code == EN_CHANGE && !widget.composing) {
            auto& node = frame->tree.find(widget.key);
            if (has(node.properties, "change"))
                send(widget, "change", text(edit_text(widget)));
        } else if (code == EN_KILLFOCUS && contents(widget.handle) != widget.last)
            submit(widget);
    } else if (widget.part == "choice") {
        if (code == CBN_SETFOCUS)
            focused(widget);
        if (widget.entry && !widget.composing && (code == CBN_EDITCHANGE || code == EN_CHANGE))
            send(widget, "change", text(edit_text(widget)));
        if (widget.entry && code == CBN_KILLFOCUS && contents(widget.entry) != widget.last)
            submit(widget);
        if (code == CBN_SELCHANGE) {
            auto i = SendMessageW(widget.handle, CB_GETCURSEL, 0, 0);
            auto& values = frame->tree.find(widget.key).options;
            if (i != CB_ERR && static_cast<size_t>(i) < values.size())
                send(widget, widget.entry ? "change" : "select", text(values[static_cast<size_t>(i)].key));
        }
    } else if (code == BN_CLICKED) {
        if (kind == "checkBox" || kind == "switch")
            send(widget, "change", flag(SendMessageW(widget.handle, BM_GETCHECK, 0, 0) == BST_CHECKED));
        else if (kind == "tabs" || kind == "segmented" || kind == "radioGroup")
            send(widget, "select", text(widget.command));
        else
            send(widget, widget.command);
    } else if (code == BN_SETFOCUS)
        focused(widget);
}
// Request data only after explicit navigation. A paint or accessibility
// query may inspect a placeholder but cannot trigger work on its own.
LRESULT CALLBACK WindowHost::navigate(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id,
                                      DWORD_PTR data) {
    if (event == WM_NCDESTROY)
        RemoveWindowSubclass(control, navigate, id);
    auto host = reinterpret_cast<WindowHost*>(data);
    if (event == WM_NOTIFY && l && reinterpret_cast<NMHDR*>(l)->code == NM_CUSTOMDRAW) {
        try {
            return host->paintRows(control, reinterpret_cast<NMHDR*>(l));
        } catch (...) {
            host->error = std::current_exception();
            return CDRF_DODEFAULT;
        }
    }
    auto result = DefSubclassProc(control, event, w, l);
    if (host->updating ||
        !(event == WM_VSCROLL || event == WM_MOUSEWHEEL || event == WM_KEYDOWN || event == WM_CHAR ||
          event == WM_LBUTTONUP || event == WM_RBUTTONUP || event == LVM_ENSUREVISIBLE))
        return result;
    try {
        auto it = host->handles.find(control);
        if (it == host->handles.end())
            return result;
        auto& current = *it->second;
        auto& node = host->frame->tree.find(current.key);
        // A system list can change its selection while moving focus. A
        // controlled table owns its keys, including on an unmodified click.
        if (node.toggle_rows() &&
            (event == WM_KEYDOWN || event == WM_CHAR || event == WM_LBUTTONUP || event == WM_RBUTTONUP))
            show_selection(control, *node.rows);
        if (event == WM_CHAR || event == WM_LBUTTONUP || event == WM_RBUTTONUP)
            return result;
        if (!has(node.properties, "page"))
            return result;
        auto row = event == LVM_ENSUREVISIBLE
                       ? static_cast<LRESULT>(w)
                       : SendMessageW(control, event == WM_KEYDOWN ? LVM_GETNEXTITEM : LVM_GETTOPINDEX,
                                      event == WM_KEYDOWN ? WPARAM(-1) : 0, LVNI_FOCUSED);
        if (row < 0 || static_cast<size_t>(row) >= node.rows->count ||
            node.rows->loaded(static_cast<size_t>(row)))
            return result;
        auto size = count(field(field(node.properties, "page"), "size"));
        if (!size)
            return result;
        auto page = static_cast<size_t>(row) / size;
        if (current.demand != page) {
            current.demand = page;
            host->send(current, "reveal", natural(static_cast<size_t>(row)));
        }
    } catch (...) {
        host->error = std::current_exception();
    }
    return result;
}
void WindowHost::table(Widget& widget, const Node& data) {
    if (widget.generation == generation)
        return;
    auto hwnd = widget.handle;
    auto source = data.rows;
    require(source->count <= 100000000, "use a paged view for more than 100 million rows");
    SendMessageW(hwnd, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
                 LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | (contrast ? LVS_EX_GRIDLINES : 0));
    auto plan = data.kind == "table" ? option(data.properties, "columnPlan", unit()) : unit();
    std::vector<int> formats(source->headings.size(), LVCFMT_LEFT);
    if (plan.kind != Kind::unit) {
        auto alignment = string_vector(field(plan, "align"));
        require(alignment.size() == formats.size() && field(data.properties, "fitColumns").kind == Kind::verb,
                "invalid native column plan");
        // A mirrored report control uses the same logical formats.
        for (size_t i = 1; i < formats.size(); ++i)
            formats[i] = alignment[i] == "center" ? LVCFMT_CENTER
                         : alignment[i] == "end"  ? LVCFMT_RIGHT
                                                  : LVCFMT_LEFT;
    }
    if (!identical(widget.column_plan, plan)) {
        widget.column_plan = plan;
        widget.table_width = -1;
    }
    if (widget.columns != source->headings || widget.column_formats != formats) {
        for (size_t i = 0; i < widget.columns.size(); ++i)
            SendMessageW(hwnd, LVM_DELETECOLUMN, 0, 0);
        widget.columns = source->headings;
        widget.column_formats = std::move(formats);
        widget.table_width = -1;
        for (size_t i = 0; i < widget.columns.size(); ++i) {
            auto title = wide(widget.columns[i]);
            LVCOLUMNW col{};
            col.mask = LVCF_FMT | LVCF_TEXT | LVCF_WIDTH;
            col.fmt = widget.column_formats[i];
            col.cx = std::max(px(120), px(16 + static_cast<int>(std::min<size_t>(60, title.size())) * 9));
            col.pszText = title.data();
            SendMessageW(hwnd, LVM_INSERTCOLUMNW, i, reinterpret_cast<LPARAM>(&col));
        }
    }
    widget.demand.reset();
    auto style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    auto multi = data.kind == "table" && has(data.properties, "selection");
    auto desired = multi ? style & ~LONG_PTR(LVS_SINGLESEL) : style | LVS_SINGLESEL;
    if (style != desired)
        SetWindowLongPtrW(hwnd, GWL_STYLE, desired);
    SendMessageW(hwnd, LVM_SETITEMCOUNT, source->count, LVSICF_NOSCROLL);
    show_selection(hwnd, *source);
    if (widget.row_key.kind != Kind::any || !source->selected_rows.empty()) {
        auto focus = widget.row_key.kind == Kind::any ? std::nullopt : source->position(widget.row_key);
        bool reveal = !focus && !source->selected_rows.empty();
        if (reveal) {
            focus = source->selected_rows.front();
            widget.row_key = source->key(*focus);
        }
        LVITEMW item{};
        item.stateMask = LVIS_FOCUSED;
        item.state = 0;
        SendMessageW(hwnd, LVM_SETITEMSTATE, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&item));
        if (focus) {
            item.state = LVIS_FOCUSED;
            SendMessageW(hwnd, LVM_SETITEMSTATE, *focus, reinterpret_cast<LPARAM>(&item));
            if (reveal)
                SendMessageW(hwnd, LVM_ENSUREVISIBLE, *focus, FALSE);
        } else
            widget.row_key = {};
    }
    InvalidateRect(hwnd, nullptr, TRUE);
}
void WindowHost::notify(NMHDR* header) {
    if (!header)
        return;
    auto it = handles.find(header->hwndFrom);
    if (it == handles.end())
        return;
    auto& widget = *it->second;
    if (widget.part != "rows" || !frame->tree.contains(widget.key))
        return;
    auto& node = frame->tree.find(widget.key);
    auto source = node.rows;
    if (!source)
        return;
    if (header->code == LVN_GETDISPINFOW) {
        auto& item = reinterpret_cast<NMLVDISPINFOW*>(header)->item;
        if ((item.mask & LVIF_TEXT) && item.iItem >= 0 && static_cast<size_t>(item.iItem) < source->count) {
            auto values = source->cells(static_cast<size_t>(item.iItem));
            if (static_cast<size_t>(item.iSubItem) < values.size())
                lstrcpynW(item.pszText, wide(values[static_cast<size_t>(item.iSubItem)]).c_str(),
                          item.cchTextMax);
        }
    } else if (!updating) {
        if (header->code == NM_SETFOCUS)
            focused(widget);
        else if (header->code == LVN_ITEMCHANGED) {
            auto& change = *reinterpret_cast<NMLISTVIEW*>(header);
            if (change.iItem < 0 || static_cast<size_t>(change.iItem) >= source->count)
                return;
            auto i = static_cast<size_t>(change.iItem);
            if ((change.uNewState & LVIS_FOCUSED) && source->loaded(i) &&
                (node.kind == "table" || node.kind == "tree"))
                widget.row_key = source->key(i);
            if (has(node.properties, "select") && (change.uNewState & LVIS_SELECTED) &&
                !(change.uOldState & LVIS_SELECTED) && !node.toggle_rows())
                send(widget, "select", natural(i));
        } else if (header->code == NM_CLICK && node.toggle_rows()) {
            auto i = reinterpret_cast<NMITEMACTIVATE*>(header)->iItem;
            if (i >= 0 && static_cast<size_t>(i) < source->count)
                send(widget, "select", natural(static_cast<size_t>(i)));
        } else if (header->code == LVN_KEYDOWN && node.toggle_rows()) {
            auto key = reinterpret_cast<NMLVKEYDOWN*>(header)->wVKey;
            auto i = SendMessageW(widget.handle, LVM_GETNEXTITEM, WPARAM(-1), LVNI_FOCUSED);
            if (i >= 0 && (key == VK_SPACE || key == VK_RETURN))
                send(widget, "select", natural(static_cast<size_t>(i)));
        } else if (header->code == NM_DBLCLK && has(node.properties, "expand")) {
            auto& change = *reinterpret_cast<NMITEMACTIVATE*>(header);
            if (change.iItem >= 0 && source->expansion(static_cast<size_t>(change.iItem)) >= 0)
                send(widget, "expand", natural(static_cast<size_t>(change.iItem)));
        } else if (header->code == LVN_KEYDOWN && has(node.properties, "expand")) {
            auto key = reinterpret_cast<NMLVKEYDOWN*>(header)->wVKey;
            auto i = SendMessageW(widget.handle, LVM_GETNEXTITEM, WPARAM(-1), LVNI_FOCUSED);
            if (i < 0)
                return;
            auto state = source->expansion(static_cast<size_t>(i));
            if ((state == 0 && key == VK_RIGHT) || (state == 1 && key == VK_LEFT) ||
                (state >= 0 && key == VK_RETURN))
                send(widget, "expand", natural(static_cast<size_t>(i)));
        }
    }
}
} // namespace hap::rt::lib::ui::win
