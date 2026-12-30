#pragma once
#include "standard/desktop/desktop.hpp"
#include "standard/desktop/windows.hpp"
#include <commctrl.h>
#include <oleacc.h>

namespace hap::rt::lib::ui::win {
struct Event {
    Frame owner;
    std::string key, action;
    V value;
};
// System handles stay on the owning UI thread. A frame stores only
// colour values and rectangles, never a brush or a retained DC.
struct Paint {
    COLORREF canvas, surface, inset, ink, muted, edge, accent, accent_ink, on_accent, critical, tone;
    Paint(const Appearance& style, bool contrast);
};
COLORREF rgb(const std::string& value);
COLORREF mix(COLORREF a, COLORREF b, int percent);
struct Surface {
    RECT bounds, clip;
    COLORREF paper, edge, stripe = CLR_INVALID;
    int radius = 0;
    bool raised = false;
    HWND editor{};
    COLORREF accent{};
};
struct Widget {
    HWND handle{}, entry{};
    std::string key, kind, command, part;
    std::wstring last;
    Strings options, columns;
    int table_width = -1;
    HFONT table_font{};
    V column_plan = unit();
    std::vector<int> column_formats;
    uint64_t generation{};
    bool composing = false, clipped = false;
    RECT region{};
    Strings ancestors;
    std::wstring name, description, shortcut;
    COLORREF paper{}, ink{};
    std::wstring placeholder;
    bool system_hint = false;
    bool button = false, hot = false, picked = false;
    std::optional<size_t> demand;
    V row_key;
};
struct Viewport {
    RECT bounds{};
    int offset = 0, extent = 0, viewport = 0;
    bool horizontal = false;
    uint64_t generation{};
};
struct Split {
    double ratio = -1;
    int first = 0, last = 0, width = 0, origin = 0;
    bool reverse = false;
    uint64_t generation{};
};
struct WindowHost {
    HWND window{};
    HICON small_icon{}, large_icon{};
    void icons();
    HFONT font{};
    LOGFONTW system_font{};
    mutable std::map<std::tuple<int, int, int>, HFONT> faces;
    std::vector<Surface> surfaces;
    COLORREF background{};
    UINT dpi = 96;
    Machine& machine;
    std::deque<Event>& queue;
    std::exception_ptr error;
    Frame frame;
    std::map<std::string, Widget> children;
    std::map<HWND, Widget*> handles;
    std::set<std::string> seen;
    uint64_t generation = 0;
    int offset = 0, extent = 0, viewport = 0;
    int page_offset = 0;
    bool repeat_layout = false, contrast = false, motion = true;
    bool updating = false, hidden = false, shown = false;
    struct Placement {
        Widget* widget;
        int x, y, width, height;
    };
    std::vector<Placement> placements;
    std::map<std::string, Split> splits;
    std::map<std::string, Viewport> viewports;
    Strings layers;
    IAccPropServices* accessibility = nullptr;
    void describe(Widget& widget, const Node& data, const std::string& part);
    void release(Widget& widget);
    bool shortcut(MSG& msg);
    void clip(Widget& widget);
    int pane(const Node&, int x, int y, int width);
    int split(const Node&, int x, int y, int width);
    bool pan(const std::string& key, int pos);
    void pan(HWND control, unsigned code);
    void wheel(POINT mouse, int amount);
    void reveal(const Widget& widget);
    explicit WindowHost(Machine& state, std::deque<Event>& events, Frame current, bool invisible);
    WindowHost(const WindowHost&) = delete;
    ~WindowHost();
    int px(int units) const {
        return MulDiv(units, static_cast<int>(dpi), 96);
    }
    void fonts();
    void update(Frame current);
    void scroll(int value);
    void arrange(bool settling = false);
    int place(const Node& node, int x, int y, int width);
    int layout(const Node& node, int x, int y, int width);
    int preferred(const Node& node, int limit) const;
    HFONT typography(const Appearance& style, std::string_view role) const;
    HFONT face(const Node& node, std::string_view part) const;
    int measure(const std::wstring& data, int width, HFONT type) const;
    int advance(const std::wstring& data, HFONT type) const;
    size_t surface(RECT box, COLORREF fill, COLORREF edge, int radius);
    void paint(HDC dc);
    void paintWidget(Widget& widget, HDC dc);
    LRESULT paintRows(HWND list, NMHDR* header);
    static LRESULT CALLBACK skin(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data);
    Widget& control(const Node& node, std::string part, LPCWSTR klass, DWORD style,
                    const std::string& content, int x, int y, int width, int height, DWORD ex = 0);
    void command(Widget& widget, unsigned code);
    void notify(NMHDR* header);
    void draw(DRAWITEMSTRUCT& data);
    void table(Widget& widget, const Node& data);
    void submit(Widget& widget);
    void send(Widget& widget, std::string action, V data = {});
    void focused(Widget& widget);
    void present();
    LRESULT message(UINT event, WPARAM w, LPARAM l);
    static LRESULT CALLBACK procedure(HWND window, UINT event, WPARAM w, LPARAM l);
    static LRESULT CALLBACK navigate(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id,
                                     DWORD_PTR data);
    static LRESULT CALLBACK divider(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id,
                                    DWORD_PTR data);
    static LRESULT CALLBACK edit(HWND control, UINT event, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data);
};
std::wstring contents(HWND control);
} // namespace hap::rt::lib::ui::win
