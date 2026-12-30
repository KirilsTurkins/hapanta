#pragma once
#include "standard/desktop/desktop.hpp"
#include "standard/desktop/host_services.hpp"
#include <algorithm>
#include <cstdint>

namespace hap::rt::lib::ui::display {
// The display owns system handles. A drawing is an immediate list of
// primitives, valid only while its frame is alive. No OS pointer enters a model.
using Color = uint32_t;
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    int right() const {
        return x + w;
    }
    int bottom() const {
        return y + h;
    }
    bool inside(int64_t a, int64_t b) const {
        return a >= x && a < right() && b >= y && b < bottom();
    }
    Rect intersect(Rect other) const;
    Rect inset(int margin) const;
};
struct Face {
    int size = 16;
    bool bold = false;
    std::string family = "system";
    auto operator<=>(const Face&) const = default;
};
struct Draw {
    enum Type { box, line, label, image } type;
    Rect rect, clip;
    Color ink;
    int weight = 0;
    Face face;
    std::string word;
    const Node* source = nullptr;
    bool rtl = false;
};
// Byte offsets into the current unmasked field. Native clients use
// either Unicode scalars (AT-SPI) or UTF-16 code units (AppKit).
// The shared identity also invalidates requests from older layouts.
struct TextRanges {
    std::vector<size_t> characters, lines, words, sentences, paragraphs;
    bool contains(size_t start, size_t end) const {
        return start <= end && std::binary_search(characters.begin(), characters.end(), start) &&
               std::binary_search(characters.begin(), characters.end(), end);
    }
};
// Only visible clusters have geometry. Keep their byte spans with the
// clipped device rectangles for native text input and reader queries.
struct GlyphBox {
    size_t begin, end;
    Rect rect;
};
// This snapshot contains only descriptions and transient control state.
// It must never hold a closure, model, password or pointer into a view.
struct Element {
    std::string key, kind, label, value, help, shortcut;
    Rect rect;
    bool enabled = false, focusable = false, focused = false, showing = false;
    std::shared_ptr<const TextRanges> ranges;
    std::vector<GlyphBox> glyphs;
    const GlyphBox* at(int64_t x, int64_t y) const;
    const GlyphBox* at(size_t offset) const;
    Rect bounds(size_t first, size_t last) const;
    size_t anchor = 0, caret = 0;
    bool undo = false, redo = false;
    bool editor = false, locked = false, masked = false, checked = false;
    bool press = false, adjustable = false;
    int position = 0, minimum = 0, maximum = 0, step = 1;
    bool numeric() const {
        return kind == "slider" || kind == "split" || (kind == "progress" && !value.empty());
    }
    // Both native accessibility APIs pass floating-point numbers. The
    // window accepts integer coordinates and snaps them in Hapanta.
    bool accepts(double number) const {
        return numeric() && adjustable && enabled && focusable && number >= minimum && number <= maximum &&
               number == int(number);
    }
};
struct Input {
    enum Type { idle, close, quit, resize, redraw, move, down, drag, up, wheel, key, access } type = idle;
    std::string window, name, typed;
    // Accessible actions keep a stable identity across intervening redraws.
    std::string target, kind;
    std::optional<int> adjustment;
    // A native input method or screen reader may specify a byte range.
    std::shared_ptr<const TextRanges> ranges;
    std::optional<std::pair<size_t, size_t>> replacement;
    int x = 0, y = 0, delta = 0;
    int clicks = 0;
    uint32_t timestamp = 0;
    bool shift = false, control = false, alt = false;
};
enum class Cursor { arrow, hand, caret, divider };
struct Device : Endpoint {
    std::shared_ptr<Channel> services = std::make_shared<Channel>(*this);
    int width = 0, height = 0;
    bool listening = false, reading_segments = false;
    bool native_order = true;
    std::vector<Element> elements;
    Rect insertion;
    ~Device() override {
        services->close();
    }
    virtual void cursor(Cursor) = 0;
    virtual int measure(const Face&, const std::string&) = 0;
    virtual void present(const std::string& title, const std::vector<Draw>&) = 0;
};
struct Host {
    virtual ~Host() = default;
    virtual std::unique_ptr<Device> open(const Window&, bool hidden, const V& icon) = 0;
    virtual Input wait(int timeout) = 0;
};
std::unique_ptr<Host> connect();
V run(const std::shared_ptr<Port>&, const V& program, Site);

struct Hit {
    const Node* node;
    Rect rect, clip;
    std::string action;
    int index;
};
// One measured line. The writing rules provide both edges of each
// glyph in visual order and both sides of each logical insertion point.
struct Projection {
    std::string text;
    std::vector<int> left, right, before, after, pixels;
    int slot(int position, bool trailing) const;
    int side(int glyph, bool at_left, bool& trailing) const;
    int hit(int x, bool& trailing, int* covered) const;
};
struct Field {
    std::string saved, draft;
    int caret = 65536, anchor = 65536;
    struct Line {
        int first, end, width;
        std::unique_ptr<Projection> visual{};
    };
    std::vector<Line> lines;
    std::string display;
    std::vector<size_t> offsets;
    std::vector<GlyphBox> visible;
    std::shared_ptr<const TextRanges> ranges;
    Face face;
    int width = -1, first = 0, page = 1, horizontal = 0, pitch = 0, goal = -1;
    // A soft break has one text offset but two visual positions. End
    // and hit testing may place the caret on the preceding row.
    bool trailing = false, rtl = false;
    bool follow = true, masked = false, locked = false;
    std::optional<V> memory;
    Rect area;
    int line_at(int point) const;
    std::string range(int start, int end) const;
    int origin(int line, bool rtl) const;
};
struct Scroll {
    std::string caption;
    bool follow = false;
    Rect cursor;
    int top = 0, left = 0, bottom = 0, right = 0, row = -1, page = 1;
};
struct ScrollBar {
    std::string owner;
    Rect track, thumb, clip;
    bool horizontal;
};
struct Palette {
    Color canvas, paper, inset, ink, muted, edge, accent, active, on, critical, danger, tone;
    explicit Palette(const Appearance&);
};
bool ascii(const std::string& value);
Color rgb(std::string_view hex);
Color blend(Color base, Color ink, int percent);

struct Panel {
    Machine& machine;
    std::unique_ptr<Device> device;
    Frame frame;
    std::vector<Draw> paint;
    std::vector<Hit> hits;
    Rect clip;
    int offset = 0, page_offset = 0, limit = 0, view_height = 0;
    bool dirty = true, reveal = false;
    std::map<std::string, Field> fields;
    std::map<std::string, Scroll> scroll;
    std::map<std::string, int> splits;
    std::vector<ScrollBar> bars;
    std::optional<ScrollBar> dragging;
    int grab = 0;
    void scrollbar(std::string id, Rect track, int current, int range, bool horizontal, Color ink);
    bool scroll_input(const Input&);
    std::string popup, held, editing, hover, last_focus;
    std::string held_action, draft_owner;
    struct {
        std::string field;
        int x = 0, y = 0, count = 0;
        uint32_t timestamp = 0;
    } previous;
    int held_index = -1;
    int option_index = 0, first_option = 0;
    Rect drop;
    explicit Panel(Machine& state, std::unique_ptr<Device> native)
        : machine(state), device(std::move(native)) {}
    V rule(const std::string&, const V&) const;
    void update(Frame);
    void present();
    void receive(const Input&);
    void key(const Input&, const Node&);
    void choose(const Node&, int index);
    void row(const Node&, int index, bool expand, bool select = true);
    void adjust(const Node&, int x, int width);
    void pointer(const Input&, const Hit&);
    void focus(const Node&);
    Frame commit();
    void edit(const Node&, std::string action, std::string typed = {}, bool extend = false);
    V edited(const Field&, const std::string&, const std::string& = {}, bool extend = false) const;
    bool focused(const Node&) const;
    bool send(const Node&, std::string_view, V = {});
    Face font(const Node&, std::string_view part = {}) const;
    int measure(const Face&, const std::string&) const;
    int preferred(const Node&, int width);
    void accessible(const Input&);
    int arrange(const Node&, int x, int y, int width);
    int place(const Node&, int x, int y, int width);
    int children(const Node&, int x, int y, int width);
    int field_row(const Node&, int x, int y, int width);
    void text_editor(const Node&, Rect);
    void command(const Node&, const std::string&, const Input&);
    void point(const Node&, const Input&);
    int character(const Field&, int line, int x, bool& trailing, int* covered = nullptr) const;
    int advance(const Field&, int line, int point) const;
    void project(Field&, const Strings& pieces) const;
    void glyphs(Rect, std::string, Face, Color, bool rtl);
    Rect focus_area(const Hit&, int height) const;
    int table(const Node&, int x, int y, int width);
    void plot(const Node&, Rect);
    int button(const Node&, Rect, const std::string&, const std::string&, int index = -1,
               bool picked = false);
    void choices(const Node&);
    void box(Rect, Color, int radius = 0);
    void line(int x, int y, int end_x, int end_y, Color, int weight = 1);
    void icon(const Node&, Rect, Color);
    void label(Rect, const std::string&, Face, Color, std::string align = "start", bool rtl = false);
    V advances(const Face&, const Strings&) const;
    Strings wrap(const std::string&, const Face&, int width) const;
    int paragraph(Rect, const std::string&, Face, Color, std::string align, bool rtl);
    void hit(const Node&, Rect, std::string action, int index = -1);
};
} // namespace hap::rt::lib::ui::display
