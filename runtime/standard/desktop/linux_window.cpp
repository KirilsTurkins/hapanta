#include "standard/desktop/surface.hpp"
#include "standard/desktop/linux_display.hpp"
#include "standard/desktop/linux_access.hpp"
#include "common/unicode.hpp"
#include <charconv>
#include <poll.h>

namespace hap::rt::lib::ui::display {
Answer file_dialog(unsigned long window, const Request& spec);
namespace {
using namespace x11;
struct Selection {
    System& x;
    Display* display;
    Id owner, clipboard, targets, utf8, plain, plain_utf8, data, incr;
    std::string contents;
    Selection(System& system, Display* server, Id root) : x(system), display(server) {
        auto intern = [&](const char* name) { return x.InternAtom(display, name, 0); };
        clipboard = intern("CLIPBOARD");
        targets = intern("TARGETS");
        utf8 = intern("UTF8_STRING");
        plain = intern("text/plain");
        plain_utf8 = intern("text/plain;charset=utf-8");
        incr = intern("INCR");
        data = intern("_HAPANTA_TEXT");
        owner = x.CreateSimpleWindow(display, root, -1, -1, 1, 1, 0, 0, 0);
        x.SelectInput(display, owner, 1 << 22);
    }
    void close() {
        x.DestroyWindow(display, owner);
    }
    bool serves(Id type) const {
        return type == utf8 || type == plain || type == plain_utf8;
    }
    void respond(const Event& e) {
        auto& r = e.request;
        auto name = r.property ? r.property : r.target;
        Event reply{};
        reply.notify.header.type = selection_notify;
        reply.notify.header.display = display;
        reply.notify.header.window = r.requestor;
        reply.notify.selection = r.selection;
        reply.notify.target = r.target;
        reply.notify.time = r.time;
        if (r.selection == clipboard && r.target == targets) {
            Id choices[]{targets, utf8, plain_utf8, plain};
            x.ChangeProperty(display, r.requestor, name, 4, 32, 0,
                             reinterpret_cast<const unsigned char*>(choices), 4);
            reply.notify.property = name;
        } else if (r.selection == clipboard && serves(r.target)) {
            x.ChangeProperty(display, r.requestor, name, r.target, 8, 0,
                             reinterpret_cast<const unsigned char*>(contents.data()), int(contents.size()));
            reply.notify.property = name;
        }
        x.SendEvent(display, r.requestor, 0, 0, &reply);
        x.Flush(display);
    }
    bool wait_for(Event& e, int type, Monotonic::time_point deadline) {
        while (Monotonic::now() < deadline) {
            context.poll();
            while (x.CheckTypedWindowEvent(display, owner, type, &e)) {
                if (type == property && e.property.atom == data && e.property.state == 0)
                    return true;
                if (type == selection_notify && e.notify.selection == clipboard && e.notify.target == utf8)
                    return true;
            }
            pollfd io{x.ConnectionNumber(display), POLLIN, 0};
            poll(&io, 1, 25);
        }
        return false;
    }
    Answer read(size_t limit) {
        auto current = x.GetSelectionOwner(display, clipboard);
        if (!current)
            return {"empty", {}};
        if (current == owner)
            return contents.size() > limit ? Answer{"limit", {}} : Answer{"read", contents};
        Event e{};
        while (x.CheckTypedWindowEvent(display, owner, property, &e)) {
        }
        x.DeleteProperty(display, owner, data);
        x.ConvertSelection(display, clipboard, utf8, data, owner, 0);
        x.Flush(display);
        auto deadline = Monotonic::now() + std::chrono::seconds(3);
        if (!wait_for(e, selection_notify, deadline))
            return {};
        if (e.notify.property != data)
            return {"empty", {}};
        std::string value;
        bool chunks = false;
        for (;;) {
            if (chunks && !wait_for(e, property, deadline))
                return {};
            Id type = 0, count = 0, after = 0;
            int format = 0;
            unsigned char* raw = nullptr;
            int status = x.GetWindowProperty(display, owner, data, 0, long((limit - value.size() + 3) / 4), 0,
                                             0, &type, &format, &count, &after, &raw);
            std::unique_ptr<unsigned char, decltype(x.Free)> bytes(raw, x.Free);
            if (status != 0)
                return {};
            if (!chunks && type == incr) {
                // Consume the initial PropertyNewValue before asking for the next chunk.
                while (x.CheckTypedWindowEvent(display, owner, property, &e)) {
                }
                chunks = true;
            } else {
                if (after || count > limit - value.size()) {
                    x.DeleteProperty(display, owner, data);
                    return {"limit", {}};
                }
                if (!serves(type) || format != 8)
                    return {"unsupported", {}};
                if (count)
                    value.append(reinterpret_cast<const char*>(raw), count);
                if (!chunks || !count) {
                    x.DeleteProperty(display, owner, data);
                    return {"read", std::move(value)};
                }
            }
            x.DeleteProperty(display, owner, data);
            x.Flush(display);
        }
    }
    Answer write(const std::string& value) {
        auto max = std::max(x.ExtendedMaxRequestSize(display), x.MaxRequestSize(display));
        if (long(value.size()) + 64 > max * 4)
            return {};
        x.SetSelectionOwner(display, clipboard, owner, 0);
        if (x.GetSelectionOwner(display, clipboard) != owner)
            return {};
        contents = value;
        return {"written", {}};
    }
};

struct Desktop;
struct Screen final : Device {
    Desktop& host;
    System& x;
    Display* display;
    Id id, buffer = 0;
    int pixels_w = 0, pixels_h = 0;
    GC* gc;
    Text* text_draw = nullptr;
    Context* input = nullptr;
    std::string key, caption;
    bool hidden;
    Cursor pointer = Cursor::arrow;
    void cursor(Cursor shape) override;
    Screen(Desktop&, const Window&, bool, const V&);
    ~Screen() override;
    Answer perform(const Request&) override;
    int measure(const Face&, const std::string&) override;
    void present(const std::string&, const std::vector<Draw>&) override;
    int runs(const Face&, const std::string&, const Ink*, int left, int baseline);
    void resize(int w, int h);
    void blit();
    void picture(const Draw&);
    void round_box(const Draw&);
    Input key_press(Key);
};
struct Desktop final : Host {
    System& x;
    Display* display;
    Method* method;
    int screen, depth, dpi = 96;
    // Xft takes device pixels. Keep the view and all hit regions in the
    // same logical coordinates and round only when crossing the X boundary.
    int px(int n) const {
        return int((int64_t(n) * dpi + (n < 0 ? -48 : 48)) / 96);
    }
    int logical(int n) const {
        return int((int64_t(n) * 96 + (n < 0 ? -dpi : dpi) / 2) / dpi);
    }
    Rect px(Rect r) const {
        int a = px(r.x), b = px(r.y);
        return {a, b, px(r.right()) - a, px(r.bottom()) - b};
    }
    Id root, map, protocols, close_id, utf8, name;
    Visual* visual;
    Selection selection;
    std::map<Id, Screen*> open_windows;
    std::deque<Input> actions;
    std::unique_ptr<Reader> reader;
    struct Family {
        Font* primary = nullptr;
        std::vector<Font*> fallback;
        std::set<unsigned> missing;
    };
    std::map<Face, Family> fonts;
    std::map<Cursor, Id> pointers;
    Desktop(System& system, Display* server)
        : x(system), display(server), method(x.OpenIM(server, nullptr, nullptr, nullptr)),
          screen(x.DefaultScreen(server)), depth(x.DefaultDepth(server, screen)),
          root(x.DefaultRootWindow(server)), map(x.DefaultColormap(server, screen)),
          protocols(x.InternAtom(server, "WM_PROTOCOLS", 0)),
          close_id(x.InternAtom(server, "WM_DELETE_WINDOW", 0)), utf8(x.InternAtom(server, "UTF8_STRING", 0)),
          name(x.InternAtom(server, "_NET_WM_NAME", 0)), visual(x.DefaultVisual(server, screen)),
          selection(x, server, root) {
        if (const char* setting = x.GetDefault(display, "Xft", "dpi")) {
            int value;
            std::string_view s(setting);
            auto end = s.data() + s.size();
            auto parsed = std::from_chars(s.data(), end, value);
            if (parsed.ec == std::errc{} && (parsed.ptr == end || *parsed.ptr == '.') && value > 0)
                dpi = std::clamp(value, 96, 384);
        }
    }
    ~Desktop() override {
        for (auto& [key, family] : fonts) {
            if (family.primary)
                x.FontClose(display, family.primary);
            for (auto* alternative : family.fallback)
                x.FontClose(display, alternative);
        }
        for (auto& [shape, id] : pointers)
            if (id)
                x.FreeCursor(display, id);
        if (method)
            x.CloseIM(method);
        selection.close();
        x.CloseDisplay(display);
    }
    std::string pattern(const Face& face) const {
        std::string family = face.family == "mono" ? "monospace" : face.family == "serif" ? "serif" : "sans";
        return family + ":pixelsize=" + std::to_string(px(face.size)) + (face.bold ? ":bold" : "");
    }
    Font* load(const Face& face) {
        auto [slot, fresh] = fonts.try_emplace(face);
        if (fresh)
            slot->second.primary = x.FontOpenName(display, screen, pattern(face).c_str());
        return slot->second.primary;
    }
    Font* glyph(const Face& face, Family& family, unsigned cp) {
        if (cp < 128 || x.CharExists(display, family.primary, cp))
            return family.primary;
        for (auto* font : family.fallback)
            if (x.CharExists(display, font, cp))
                return font;
        // Bound font discovery even if an untrusted label contains
        // thousands of distinct symbols with no installed glyph.
        if (family.missing.size() + family.fallback.size() < 32 && !family.missing.contains(cp)) {
            char hex[9]{};
            std::to_chars(hex, hex + 8, cp, 16);
            auto request = pattern(face) + ":charset=" + hex;
            if (auto* alternative = x.FontOpenName(display, screen, request.c_str())) {
                if (x.CharExists(display, alternative, cp)) {
                    family.fallback.push_back(alternative);
                    return alternative;
                }
                x.FontClose(display, alternative);
            }
            family.missing.insert(cp);
        }
        return family.primary;
    }
    std::unique_ptr<Device> open(const Window& window, bool hidden, const V& icon) override {
        if (open_windows.empty() && !hidden)
            reader = screen_reader(actions);
        return std::make_unique<Screen>(*this, window, hidden, icon);
    }
    Input wait(int timeout) override;
};

Answer Screen::perform(const Request& request) {
    if (request.type == Request::read)
        return host.selection.read(request.limit);
    if (request.type == Request::write)
        return host.selection.write(request.value);
    return file_dialog(id, request);
}
// _NET_WM_ICON has two dimension words followed by straight-alpha
// ARGB. Xlib expects native longs even though the wire format is 32 bit.
void install_icon(System& x, Display* display, Id window, V pixels) {
    if (pixels.shape.size() != 3)
        return;
    std::vector<Id> property(2 + pixels.size() / 4);
    property[0] = property[1] = pixels.shape[0].length;
    pixels.shape = vector_shape(pixels.size());
    auto data = reinterpret_cast<const unsigned char*>(octet_view(pixels).data());
    for (size_t i = 0; i < pixels.size(); i += 4)
        property[2 + i / 4] =
            (Id(data[i + 3]) << 24) | (Id(data[i]) << 16) | (Id(data[i + 1]) << 8) | data[i + 2];
    auto name = x.InternAtom(display, "_NET_WM_ICON", 0);
    constexpr Id cardinal = 6;
    auto chunk = static_cast<size_t>(x.MaxRequestSize(display) - 16);
    for (size_t offset = 0; offset < property.size(); offset += chunk) {
        auto n = std::min(chunk, property.size() - offset);
        x.ChangeProperty(display, window, name, cardinal, 32, offset ? 2 : 0,
                         reinterpret_cast<const unsigned char*>(property.data() + offset), int(n));
    }
}
Screen::Screen(Desktop& system, const Window& w, bool hide, const V& icon)
    : host(system), x(system.x), display(system.display), key(w.key), hidden(hide) {
    native_order = false;
    auto dim = [](const V& v, size_t i) { return static_cast<int>(count(cell(v, i))); };
    Hints hints{};
    hints.flags = minimum_size | (w.centered ? position : 0);
    int wide = std::clamp(x.DisplayWidth(display, host.screen), 1, 16384);
    int tall = std::clamp(x.DisplayHeight(display, host.screen), 1, 16384);
    hints.min_width = std::min(wide, host.px(dim(w.minimum, 0)));
    hints.min_height = std::min(tall, host.px(dim(w.minimum, 1)));
    hints.width = std::min(wide, host.px(dim(w.size, 0)));
    hints.height = std::min(tall, host.px(dim(w.size, 1)));
    if (w.centered) {
        hints.x = std::max(0, (x.DisplayWidth(display, host.screen) - hints.width) / 2);
        hints.y = std::max(0, (x.DisplayHeight(display, host.screen) - hints.height) / 2);
    }
    id = x.CreateSimpleWindow(display, host.root, hints.x, hints.y, hints.width, hints.height, 0, 0,
                              rgb(w.tree.visible().style.canvas));
    x.SelectInput(display, id, input_mask);
    x.SetWMProtocols(display, id, &host.close_id, 1);
    x.SetWMNormalHints(display, id, &hints);
    install_icon(x, display, id, icon);
    gc = x.CreateGC(display, id, 0, nullptr);
    if (host.method)
        input =
            x.CreateIC(host.method, "inputStyle", 0x0408UL, "clientWindow", id, "focusWindow", id, nullptr);
    resize(hints.width, hints.height);
    reading_segments = listening = !!host.reader;
    host.open_windows.emplace(id, this);
}
Screen::~Screen() {
    if (listening)
        host.reader->remove(key);
    host.open_windows.erase(id);
    if (input)
        x.DestroyIC(input);
    if (text_draw)
        x.DrawDestroy(text_draw);
    if (buffer)
        x.FreePixmap(display, buffer);
    x.FreeGC(display, gc);
    x.DestroyWindow(display, id);
}
void Screen::cursor(Cursor shape) {
    if (pointer == shape)
        return;
    pointer = shape;
    auto& cursor = host.pointers[shape];
    if (!cursor && shape != Cursor::arrow) {
        // Standard X cursor font glyphs, hand2, xterm and sb_h_double_arrow.
        unsigned glyph = shape == Cursor::hand ? 60 : shape == Cursor::caret ? 152 : 108;
        cursor = x.CreateFontCursor(display, glyph);
    }
    x.DefineCursor(display, id, cursor);
}
void Screen::resize(int w, int h) {
    if (text_draw)
        x.DrawDestroy(text_draw);
    if (buffer)
        x.FreePixmap(display, buffer);
    pixels_w = std::clamp(w, 1, 16384);
    pixels_h = std::clamp(h, 1, 16384);
    width = (pixels_w * 96 + host.dpi - 1) / host.dpi;
    height = (pixels_h * 96 + host.dpi - 1) / host.dpi;
    buffer = x.CreatePixmap(display, id, pixels_w, pixels_h, host.depth);
    text_draw = x.DrawCreate(display, buffer, host.visual, host.map);
}
const unsigned char* bytes_of(const std::string& value) {
    return reinterpret_cast<const unsigned char*>(value.data());
}
int Screen::measure(const Face& face, const std::string& value) {
    return host.logical(runs(face, value, nullptr, 0, 0));
}
// XGlyphInfo uses a signed 16-bit advance. Measure and draw the same
// bounded UTF-8 runs, switching to an installed face for missing glyphs.
int Screen::runs(const Face& face, const std::string& value, const Ink* ink, int left, int baseline) {
    Font* font = host.load(face);
    require(font, "system font unavailable");
    auto& family = host.fonts.at(face);
    size_t from = 0, limit = std::clamp(24576 / host.px(face.size), 16, 192);
    int advance = 0;
    auto flush = [&](size_t end) {
        if (end == from)
            return;
        auto bytes = bytes_of(value) + from;
        int n = int(end - from);
        Extents m{};
        x.TextExtentsUtf8(display, font, bytes, n, &m);
        int start = left + advance;
        if (ink && start <= pixels_w && start + m.advance >= 0)
            x.DrawStringUtf8(text_draw, ink, font, start, baseline, bytes, n);
        advance += m.advance;
        from = end;
    };
    for (size_t i = 0; i < value.size();) {
        auto at = i;
        auto cp = scalar_at(value, i);
        require(cp >= 0, "invalid display text");
        auto* next = host.glyph(face, family, unsigned(cp));
        if (next != font || i - from > limit) {
            flush(at);
            font = next;
        }
    }
    flush(value.size());
    return advance;
}
void Screen::blit() {
    if (!hidden) {
        x.SetClipMask(display, gc, 0);
        x.CopyArea(display, buffer, id, gc, 0, 0, pixels_w, pixels_h, 0, 0);
    }
    x.Flush(display);
}
void Screen::round_box(const Draw& op) {
    auto r = op.rect;
    auto radius = op.weight;
    if (!radius || r.h > 32000 || r.w > 32000) {
        auto part = r.intersect(op.clip);
        x.FillRectangle(display, buffer, gc, part.x, part.y, part.w, part.h);
        return;
    }
    int diameter = radius * 2;
    if (r.h > diameter)
        x.FillRectangle(display, buffer, gc, r.x, r.y + radius, r.w, r.h - diameter);
    if (r.w > diameter)
        x.FillRectangle(display, buffer, gc, r.x + radius, r.y, r.w - diameter, r.h);
    for (int a : {r.x, r.right() - diameter})
        for (int b : {r.y, r.bottom() - diameter})
            x.FillArc(display, buffer, gc, a, b, diameter, diameter, 0, 360 * 64);
}
void Screen::picture(const Draw& op) {
    auto r = op.rect.intersect(op.clip);
    if (!r.w || !r.h)
        return;
    auto pixels = field(op.source->properties, "pixels");
    int w = int(pixels.shape[1].length), h = int(pixels.shape[0].length);
    pixels.shape = vector_shape(pixels.size());
    auto source = octet_view(pixels);
    auto raw = reinterpret_cast<const unsigned char*>(source.data());
    auto data = static_cast<Color*>(std::malloc(size_t(r.w) * r.h * 4));
    if (!data)
        throw std::bad_alloc();
    for (int j = 0; j < r.h; ++j) {
        int row = ((j + r.y - op.rect.y) * h / op.rect.h) * w;
        for (int i = 0; i < r.w; ++i) {
            auto p = raw + 4 * (row + (i + r.x - op.rect.x) * w / op.rect.w);
            data[j * r.w + i] =
                blend(op.ink, (Color(p[0]) << 16) | (Color(p[1]) << 8) | p[2], (p[3] * 100 + 127) / 255);
        }
    }
    auto image = x.CreateImage(display, host.visual, host.depth, 2, 0, reinterpret_cast<char*>(data), r.w,
                               r.h, 32, r.w * 4);
    if (image) {
        x.PutImage(display, buffer, gc, image, 0, 0, r.x, r.y, r.w, r.h);
        x.DestroyImage(image);
    } else
        std::free(data);
}
void Screen::present(const std::string& title, const std::vector<Draw>& drawing) {
    bool first = caption.empty();
    if (caption != title) {
        x.StoreName(display, id, title.c_str());
        x.ChangeProperty(display, id, host.name, host.utf8, 8, 0, bytes_of(title), int(title.size()));
        caption = title;
    }
    for (auto& source : drawing) {
        Draw scaled;
        if (host.dpi != 96) {
            scaled = source;
            scaled.rect = host.px(source.rect);
            scaled.clip = host.px(source.clip);
            scaled.weight = host.px(source.weight);
            if (scaled.type == Draw::box)
                scaled.weight = std::min({scaled.weight, scaled.rect.w / 2, scaled.rect.h / 2});
        }
        auto& op = host.dpi != 96 ? scaled : source;
        auto clip = op.clip;
        if (clip.w <= 0 || clip.h <= 0)
            continue;
        Rectangle scissor{short(clip.x), short(clip.y), static_cast<unsigned short>(clip.w),
                          static_cast<unsigned short>(clip.h)};
        auto r = op.rect;
        if (op.type == Draw::label) {
            auto f = host.load(op.face);
            require(f && text_draw, "system font unavailable");
            auto channel = [&](int shift) {
                return static_cast<unsigned short>(((op.ink >> shift) & 255) * 257);
            };
            Ink ink{op.ink, channel(16), channel(8), channel(0), 65535};
            x.DrawSetClipRectangles(text_draw, 0, 0, &scissor, 1);
            int baseline = r.y + (r.h + f->ascent - f->descent) / 2;
            runs(op.face, op.word, &ink, r.x, baseline);
        } else {
            x.SetClipRectangles(display, gc, 0, 0, &scissor, 1, 0);
            x.SetForeground(display, gc, op.ink);
            if (op.type == Draw::line) {
                x.SetLineAttributes(display, gc, op.weight, 0, 2, 1);
                x.DrawLine(display, buffer, gc, r.x, r.y, r.right(), r.bottom());
            } else if (op.type == Draw::image)
                picture(op);
            else
                round_box(op);
        }
    }
    if (first && !hidden)
        x.MapRaised(display, id);
    if (listening) {
        Id child = 0;
        int left = 0, top = 0;
        x.TranslateCoordinates(display, id, host.root, 0, 0, &left, &top, &child);
        auto scaled = elements;
        for (auto& item : scaled) {
            item.rect = host.px(item.rect);
            for (auto& glyph : item.glyphs)
                glyph.rect = host.px(glyph.rect);
        }
        host.reader->publish(key, title, {left, top, pixels_w, pixels_h}, scaled);
    }
    blit();
}

std::string key_name(Id symbol) {
    switch (symbol) {
    case 0xff08:
        return "Backspace";
    case 0xff09:
    case 0xfe20:
        return "Tab";
    case 0xff0d:
    case 0xff8d:
        return "Enter";
    case 0xff1b:
        return "Escape";
    case 0x20:
        return "Space";
    case 0xff50:
        return "Home";
    case 0xff51:
        return "Left";
    case 0xff52:
        return "Up";
    case 0xff53:
        return "Right";
    case 0xff54:
        return "Down";
    case 0xff55:
        return "PageUp";
    case 0xff56:
        return "PageDown";
    case 0xff57:
        return "End";
    case 0xffff:
        return "Delete";
    default:
        if (symbol >= 'a' && symbol <= 'z')
            symbol -= 'a' - 'A';
        if (symbol >= 33 && symbol < 127)
            return std::string(1, char(symbol));
        return {};
    }
}
Input Screen::key_press(Key event) {
    Input out;
    out.type = Input::key;
    out.window = key;
    out.control = (event.state & ctrl) != 0;
    out.alt = (event.state & alt) != 0;
    out.shift = (event.state & shift) != 0;
    out.name = key_name(x.LookupKeysym(&event, 0));
    char value[4096];
    Id symbol = 0;
    int status = 0;
    int n = input ? x.utf8LookupString(input, &event, value, sizeof(value), &symbol, &status)
                  : x.LookupString(&event, value, sizeof(value), &symbol, nullptr);
    if (out.name.empty())
        out.name = key_name(symbol);
    if (n > 0 && n <= int(sizeof(value)) && static_cast<unsigned char>(value[0]) >= 32 && value[0] != 127) {
        if (input)
            out.typed.assign(value, n);
        else
            for (int i = 0; i < n; ++i)
                out.typed += scalar_string(static_cast<unsigned char>(value[i]));
    }
    return out;
}
Input Desktop::wait(int timeout) {
    if (reader)
        reader->process_requests();
    if (!actions.empty()) {
        auto event = std::move(actions.front());
        actions.pop_front();
        return event;
    }
    if (!x.Pending(display)) {
        pollfd io[]{{x.ConnectionNumber(display), POLLIN, 0},
                    {reader ? reader->descriptor() : -1, POLLIN, 0}};
        if (poll(io, 2, timeout) <= 0 || !x.Pending(display))
            return {};
    }
    Event e{};
    x.NextEvent(display, &e);
    if (x.FilterEvent(&e, 0))
        return {};
    if (e.header.window == selection.owner) {
        if (e.header.type == selection_request)
            selection.respond(e);
        else if (e.header.type == selection_clear &&
                 x.GetSelectionOwner(display, selection.clipboard) != selection.owner)
            selection.contents.clear();
        return {};
    }
    auto found = open_windows.find(e.header.window);
    if (found == open_windows.end())
        return {};
    auto& screen = *found->second;
    Input out;
    out.window = screen.key;
    switch (e.header.type) {
    case client:
        if (e.message.protocol == protocols && e.message.format == 32 && Id(e.message.values[0]) == close_id)
            out.type = Input::close;
        break;
    case expose:
        screen.blit();
        break;
    case configure:
        if (screen.pixels_w != e.configure.width || screen.pixels_h != e.configure.height) {
            screen.resize(e.configure.width, e.configure.height);
            out.type = Input::resize;
        } else if (reader)
            out.type = Input::redraw;
        break;
    case focus_in:
        if (screen.input)
            x.SetICFocus(screen.input);
        break;
    case focus_out:
        if (screen.input)
            x.UnsetICFocus(screen.input);
        break;
    case key_down:
        return screen.key_press(e.key);
    case motion:
    case button_down:
    case button_up:
        out.timestamp = static_cast<uint32_t>(e.key.time);
        out.x = logical(e.key.x);
        out.y = logical(e.key.y);
        out.shift = (e.key.state & shift) != 0;
        if (e.header.type == motion)
            out.type = (e.key.state & held) ? Input::drag : Input::move;
        else if (e.key.code == 1)
            out.type = e.header.type == button_down ? Input::down : Input::up;
        else if (e.header.type == button_down && e.key.code >= 4 && e.key.code <= 7) {
            out.type = Input::wheel;
            out.shift = out.shift || e.key.code >= 6;
            out.delta = e.key.code % 2 ? 1 : -1;
        }
        break;
    }
    return out;
}
} // namespace
std::unique_ptr<Host> connect() {
    static x11::System system;
    if (!system.ok)
        return {};
    auto display = system.OpenDisplay(nullptr);
    if (!display)
        return {};
    auto host = std::make_unique<Desktop>(system, display);
    if ((host->depth != 24 && host->depth != 32) || !host->load(Face{}))
        return {};
    return host;
}
} // namespace hap::rt::lib::ui::display
