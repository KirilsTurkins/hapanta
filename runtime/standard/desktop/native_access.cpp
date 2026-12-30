#include "standard/desktop/windows.hpp"
#include <initguid.h>
#include "standard/desktop/native_ui.hpp"

#pragma comment(lib, "oleacc.lib")
#pragma comment(lib, "uuid.lib")

namespace hap::rt::lib::ui::win {
namespace {
constexpr DWORD object = static_cast<DWORD>(OBJID_CLIENT);
}
// Keep the system's native roles, state, value and default action. Attach
// just the labels that would otherwise be inferred from sibling order.
void WindowHost::describe(Widget& widget, const Node& data, const std::string& part) {
    if (!accessibility)
        return;
    auto annotate = [&](MSAAPROPID id, std::wstring& last, const std::string& content) {
        auto value = wide(content);
        if (last == value)
            return;
        auto hr = value.empty()
                      ? accessibility->ClearHwndProps(widget.handle, object, CHILDID_SELF, &id, 1)
                      : accessibility->SetHwndPropStr(widget.handle, object, CHILDID_SELF, id, value.c_str());
        if (SUCCEEDED(hr))
            last = std::move(value);
    };
    if (part == "edit" || part == "choice" || part == "rows" || part == "press" || part == "progress" ||
        part == "slider" || part == "mark")
        annotate(PROPID_ACC_NAME, widget.name,
                 data.kind == "button" ? name(data.properties, "accessible", data.label.c_str())
                                       : data.label);
    else if (part == "up" || part == "down")
        annotate(PROPID_ACC_NAME, widget.name, (part == "up" ? "Increase " : "Decrease ") + data.label);
    if (part.starts_with("option:")) {
        auto key = std::string_view(part).substr(7);
        for (auto& choice : data.options)
            if (choice.key == key)
                annotate(PROPID_ACC_NAME, widget.name,
                         data.label.empty() ? choice.label : data.label + " · " + choice.label);
    }
    if (!widget.command.empty()) {
        annotate(PROPID_ACC_DESCRIPTION, widget.description, data.description);
        annotate(PROPID_ACC_KEYBOARDSHORTCUT, widget.shortcut, data.accelerator);
    }
}
void WindowHost::release(Widget& widget) {
    if (!accessibility || (widget.name.empty() && widget.description.empty() && widget.shortcut.empty()))
        return;
    MSAAPROPID props[]{PROPID_ACC_NAME, PROPID_ACC_DESCRIPTION, PROPID_ACC_KEYBOARDSHORTCUT};
    accessibility->ClearHwndProps(widget.handle, object, CHILDID_SELF, props, 3);
}
bool WindowHost::shortcut(MSG& msg) {
    if (msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN)
        return false;
    auto key = msg.wParam;
    auto widget = handles.find(msg.hwnd);
    Widget* current = widget == handles.end() ? nullptr : widget->second;
    if (current && current->composing)
        return false;
    // Keep a single-line draft editable and accept a dialog on Return.
    // Date, number and user-supplied commit handlers get the key first.
    if (current && current->part == "choice" && (key == VK_ESCAPE || key == VK_RETURN) &&
        SendMessageW(current->handle, CB_GETDROPPEDSTATE, 0, 0))
        return false;
    if (current && !frame->tree.modal.empty() && (current->part == "edit" || current->entry) &&
        current->kind != "textArea" && key == VK_RETURN && frame->tree.accept != frame->tree.dismiss &&
        !has(frame->tree.find(current->key).properties, "commit"))
        current = nullptr;
    // A command search keeps its caret while the model moves the result cursor.
    if (current && current->kind == "searchField" && msg.message == WM_KEYDOWN &&
        has(frame->tree.find(current->key).properties, "move")) {
        if (key == VK_UP || key == VK_DOWN) {
            send(*current, "move", text(key == VK_UP ? "up" : "down"));
            return true;
        }
        if (key == VK_RETURN)
            current = nullptr;
    }
    if (current && current->kind == "button" && msg.message == WM_KEYDOWN) {
        const auto& cell = frame->tree.find(current->key);
        if (!cell.calendar.empty()) {
            const char* move = key == VK_LEFT    ? (cell.style.rtl ? "next" : "previous")
                               : key == VK_RIGHT ? (cell.style.rtl ? "previous" : "next")
                               : key == VK_UP    ? "up"
                               : key == VK_DOWN  ? "down"
                               : key == VK_HOME  ? "home"
                               : key == VK_END   ? "end"
                               : key == VK_PRIOR ? "pageUp"
                               : key == VK_NEXT  ? "pageDown"
                                                 : nullptr;
            if (move) {
                send(*current, "move", text(move));
                return true;
            }
        }
    }
    if (current &&
        (current->kind == "tabs" || current->kind == "radioGroup" || current->kind == "segmented")) {
        if (key == VK_LEFT || key == VK_RIGHT || key == VK_UP || key == VK_DOWN || key == VK_HOME ||
            key == VK_END) {
            const auto& group = frame->tree.find(current->key);
            auto it = std::find_if(group.options.begin(), group.options.end(),
                                   [&](const auto& c) { return c.key == current->command; });
            if (it == group.options.end())
                return false;
            auto count = group.options.size();
            auto pos = static_cast<size_t>(it - group.options.begin());
            bool reverse = key == VK_UP || (group.style.rtl ? key == VK_RIGHT : key == VK_LEFT);
            auto next = key == VK_HOME  ? 0
                        : key == VK_END ? count - 1
                                        : (pos + (reverse ? count - 1 : 1)) % count;
            auto& target = children.at(group.key + "|" + group.kind + "|option:" + group.options[next].key);
            SetFocus(target.handle);
            send(target, "select", text(target.command));
            return true;
        }
    }
    std::string chord;
    if (key == VK_ESCAPE)
        chord = "Escape";
    else if (key == VK_RETURN) {
        if (current && (current->part == "press" || current->part == "edit" || current->entry ||
                        current->kind == "tabs" || current->part == "rows"))
            return false;
        chord = "Enter";
    } else {
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        bool alt = GetKeyState(VK_MENU) < 0;
        if (ctrl == alt || !((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')))
            return false;
        if (ctrl && current && (current->part == "edit" || current->entry) &&
            std::string_view("ACVXYZ").find(static_cast<char>(key)) != std::string_view::npos)
            return false;
        chord = ctrl ? "Ctrl+" : "Alt+";
        if (GetKeyState(VK_SHIFT) < 0)
            chord += "Shift+";
        chord.push_back(static_cast<char>(key));
    }
    auto target = frame->tree.shortcut(chord);
    if (target.empty())
        return false;
    if (!(msg.lParam & (LPARAM{1} << 30)))
        queue.push_back({frame, target, "press", {}});
    return true;
}
} // namespace hap::rt::lib::ui::win
