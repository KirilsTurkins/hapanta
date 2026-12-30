#include "standard/desktop/surface.hpp"
#include <charconv>

namespace hap::rt::lib::ui::display {
Rect Rect::intersect(Rect b) const {
    int a = std::max(x, b.x), t = std::max(y, b.y);
    return {a, t, std::max(0, std::min(right(), b.right()) - a),
            std::max(0, std::min(bottom(), b.bottom()) - t)};
}
Rect Rect::inset(int m) const {
    return {x + m, y + m, std::max(0, w - 2 * m), std::max(0, h - 2 * m)};
}
Color rgb(std::string_view hex) {
    Color color = 0;
    std::from_chars(hex.data() + 1, hex.data() + hex.size(), color, 16);
    return color;
}
Color blend(Color base, Color ink, int percent) {
    auto part = [&](int shift) {
        return ((((base >> shift) & 255) * (100 - percent) + ((ink >> shift) & 255) * percent) / 100)
               << shift;
    };
    return part(0) | part(8) | part(16);
}
Palette::Palette(const Appearance& a)
    : canvas(rgb(a.canvas)), paper(rgb(a.surface)), inset(rgb(a.inset)), ink(rgb(a.ink)), muted(rgb(a.muted)),
      edge(rgb(a.edge)), accent(rgb(a.accent)), active(rgb(a.accent_ink)), on(rgb(a.on_accent)),
      critical(rgb(a.critical)), danger(rgb(a.on_critical)) {
    tone = a.tone == "accent"     ? active
           : a.tone == "muted"    ? muted
           : a.tone == "critical" ? critical
           : a.tone == "positive" ? rgb(a.positive)
           : a.tone == "warning"  ? rgb(a.warning)
                                  : ink;
}
Face Panel::font(const Node& n, std::string_view part) const {
    auto role = n.font_role(part);
    auto face = machine.typeface(role);
    return {(n.style.font_size * face.size + 8) / 16, face.bold, role == "code" ? "mono" : n.style.family};
}
int Panel::measure(const Face& face, const std::string& value) const {
    return value.empty() ? 0 : device->measure(face, value);
}
void Panel::box(Rect rect, Color color, int radius) {
    auto part = rect.intersect(clip);
    if (part.w && part.h)
        paint.push_back({Draw::box, rect, clip, color, std::min({radius, rect.w / 2, rect.h / 2}), {}, {}});
}
void Panel::line(int x, int y, int end_x, int end_y, Color ink, int weight) {
    if (std::max(y, end_y) + weight >= clip.y && std::min(y, end_y) - weight < clip.bottom())
        paint.push_back({Draw::line, {x, y, end_x - x, end_y - y}, clip, ink, weight, {}, {}});
}
void Panel::icon(const Node& n, Rect r, Color ink) {
    auto x = [&](int i) { return r.x + (r.w * i + 12) / 24; };
    auto y = [&](int i) { return r.y + (r.h * i + 12) / 24; };
    for (auto& v : n.strokes)
        line(x(v[0]), y(v[1]), x(v[2]), y(v[3]), ink, std::max(1, r.w / 10));
}
bool ascii(const std::string& value) {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) { return ch <= 127; });
}
void Panel::glyphs(Rect r, std::string value, Face type, Color ink, bool rtl) {
    auto part = r.intersect(clip);
    if (!value.empty() && part.w && part.h)
        paint.push_back({Draw::label, r, part, ink, 0, std::move(type), std::move(value), nullptr, rtl});
}
void Panel::label(Rect rect, const std::string& word, Face type, Color color, std::string align, bool rtl) {
    auto part = rect.intersect(clip);
    if (word.empty() || !part.w || !part.h)
        return;
    if (align == "center" || (align == "end") != rtl) {
        int free = rect.w - measure(type, word);
        rect.x += align == "center" ? free / 2 : free;
    }
    auto display = word;
    if (!device->native_order && !ascii(word)) {
        auto result = rule("project", record({{"rtl", flag(rtl)}, {"value", text(word)}}));
        if (has(result, "text"))
            display = string(field(result, "text"));
    }
    paint.push_back({Draw::label, rect, part, color, 0, std::move(type), std::move(display), nullptr, rtl});
}
V Panel::advances(const Face& face, const Strings& pieces) const {
    Cells widths;
    widths.reserve(pieces.size());
    std::map<std::string, int> measured;
    for (auto& s : pieces) {
        auto [entry, fresh] = measured.try_emplace(s, 0);
        if (fresh)
            entry->second = s == "\n" || s == "\r\n" || s == "\r" ? -1 : std::max(1, measure(face, s));
        widths.push_back(integer(entry->second));
    }
    return list(widths, integer(0));
}
Strings Panel::wrap(const std::string& value, const Face& face, int width) const {
    if (value.find_first_of("\r\n\v\f") == value.npos && value.find("\xc2\x85") == value.npos &&
        value.find("\xe2\x80\xa8") == value.npos && value.find("\xe2\x80\xa9") == value.npos &&
        measure(face, value) <= width)
        return {value};
    auto word = text(value);
    auto pieces = string_vector(rule("pieces", word));
    return string_vector(rule("paragraph", record({{"value", word},
                                                   {"widths", advances(face, pieces)},
                                                   {"limit", integer(std::max(1, width))}})));
}
int Panel::paragraph(Rect r, const std::string& s, Face type, Color color, std::string align, bool rtl) {
    if (s.empty())
        return 0;
    int height = type.size + std::max(5, type.size / 3), top = r.y;
    for (auto& row : wrap(s, type, r.w)) {
        label({r.x, top, r.w, height}, row, type, color, align, rtl);
        top += height;
    }
    return top - r.y;
}
void Panel::hit(const Node& n, Rect rect, std::string action, int index) {
    if (n.available(action))
        hits.push_back({&n, rect, clip, std::move(action), index});
}
// An unusually short scroll view may have room for a row but not
// both the row and its header. Prioritize the keyboard cursor.
Rect Panel::focus_area(const Hit& hit, int height) const {
    if (hit.action == "rows" && hit.rect.h > height)
        return scroll.at(hit.node->key).cursor;
    return hit.rect;
}
int Panel::preferred(const Node& n, int width) {
    auto& k = n.kind;
    if ((k == "theme" || k == "style" || k == "enabled") && n.children.size() == 1)
        return preferred(n.children.front(), width);
    if (k == "flow") {
        int w = 0;
        for (auto& child : n.children)
            w = std::min(width, w + (w ? n.style.gap : 0) + preferred(child, width));
        return std::max(1, w);
    }
    if (k == "avatar" || k == "space" || (k == "icon" && !n.strokes.empty()))
        return std::min(width, std::max(1, n.size));
    if (k == "text" || k == "heading" || k == "live" || k == "badge" || k == "button" || k == "link" ||
        n.toggle()) {
        int pad = n.toggle() ? 64 : k == "badge" ? 22 : k == "button" || k == "link" ? 36 : 3;
        return std::min(width, measure(font(n), machine.caption(n)) + pad + (n.strokes.empty() ? 0 : 27));
    }
    return width;
}

int Panel::children(const Node& n, int x, int y, int width) {
    if (n.children.empty())
        return 0;
    auto& k = n.kind;
    int gap = n.style.gap;
    if (k == "stack") {
        int high = 0;
        for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
            high = std::max(high, place(*it, x, y, width));
        return high;
    }
    if (k == "scroll") {
        bool vertical = n.variant == "vertical";
        auto& pos = scroll[n.key];
        Rect view{x, y, width, n.size};
        auto saved = clip;
        clip = clip.intersect(view);
        hit(n, view, "scroll");
        int extent = vertical ? width - 10 : std::max(n.maximum, width);
        auto start = hits.size(), layer = paint.size(), bar = bars.size();
        auto descriptions = device->elements.size();
        auto fill = [&] {
            int outer = view_height;
            view_height = std::min(view_height, view.h);
            auto h = place(n.children.front(), x - pos.left, y - pos.top, std::max(1, extent));
            view_height = outer;
            pos.bottom = vertical ? std::max(0, h - view.h) : 0;
            pos.right = std::max(0, extent - width);
        };
        fill();
        int top = pos.top, left = pos.left;
        if (reveal) {
            for (size_t i = start; i < hits.size(); ++i) {
                if (!focused(*hits[i].node))
                    continue;
                auto r = focus_area(hits[i], view.h);
                if (r.y < y)
                    top += r.y - y;
                else if (r.bottom() > view.bottom())
                    top += r.bottom() - view.bottom();
                if (r.x < x)
                    left += r.x - x;
                else if (r.right() > view.right())
                    left += r.right() - view.right();
                break;
            }
        }
        top = std::clamp(top, 0, pos.bottom);
        left = std::clamp(left, 0, pos.right);
        if (top != pos.top || left != pos.left) {
            pos.top = top;
            pos.left = left;
            hits.resize(start);
            paint.resize(layer);
            bars.resize(bar);
            device->elements.resize(descriptions);
            fill();
        }
        auto color = Palette(n.style).muted;
        scrollbar(n.key, {view.right() - 10, y, 10, view.h}, pos.top, pos.bottom, false, color);
        scrollbar(n.key, {x, view.bottom() - 10, width, 10}, pos.left, pos.right, true, color);
        clip = saved;
        return view.h;
    }
    if (k == "split" && width >= n.minimum + n.maximum + 12) {
        int pos = splits.try_emplace(n.key, n.position).first->second;
        int left = std::clamp((width - 12) * pos / 100, n.minimum, width - 12 - n.maximum);
        int right = width - 12 - left;
        int bar = x + (n.style.rtl ? right : left);
        int height = place(n.children[0], n.style.rtl ? bar + 12 : x, y, left);
        height = std::max(height, place(n.children[1], n.style.rtl ? x : bar + 12, y, right));
        auto c = Palette(n.style);
        box({bar + 4, y, 4, height}, focused(n) ? c.accent : c.edge, 2);
        auto saved = clip;
        clip = clip.intersect({bar, y, 12, height});
        hit(n, {x, y, width, height}, "split");
        clip = saved;
        return height;
    }
    if (k != "row" && k != "menu" && k != "toolbar" && k != "flow" && k != "breadcrumbs" && k != "tiles" &&
        k != "weeks") {
        int height = 0;
        for (auto& v : n.children) {
            int before = height ? gap : 0;
            int h = place(v, x, y + height + before, width);
            if (h)
                height += before + h;
        }
        return height;
    }
    Cells widths, stops;
    bool flow = k == "flow" || k == "breadcrumbs";
    for (auto& v : n.children)
        widths.push_back(integer(flow ? preferred(v, width) : 1));
    for (int stop : n.stops)
        stops.push_back(integer(stop));
    auto layout = rule("tracks", record({{"kind", text(k)},
                                         {"limit", integer(width)},
                                         {"widths", list(widths)},
                                         {"gap", integer(gap)},
                                         {"minimum", integer(n.minimum)},
                                         {"columns", integer(n.columns)},
                                         {"stops", list(stops, integer(0))},
                                         {"rtl", flag(n.style.rtl)},
                                         {"justify", text(n.style.justify)}}));
    auto left = field(layout, "left"), span = field(layout, "width"), lines = field(layout, "line");
    int line = 0, top = 0, height = 0;
    for (size_t i = 0; i < n.children.size(); ++i) {
        if (index(cell(lines, i)) != line) {
            top += height + gap;
            height = 0;
            ++line;
        }
        auto w = std::max(1, static_cast<int>(index(cell(span, i))));
        int a = static_cast<int>(index(cell(left, i)));
        height = std::max(height, place(n.children[i], x + a, y + top, w));
    }
    return top + height;
}

int Panel::place(const Node& n, int x, int y, int width) {
    if (!device->listening || (n.label.empty() && !n.focusable()))
        return arrange(n, x, y, width);
    auto& entries = device->elements;
    auto at = entries.size();
    entries.emplace_back();
    auto height = arrange(n, x, y, width);
    auto& e = entries[at];
    e.key = n.key;
    e.kind = n.kind;
    e.rect = {x, y, width, height};
    auto visible = clip.intersect(e.rect);
    e.showing = visible.w > 0 && visible.h > 0;
    e.label = n.label;
    e.help = n.description;
    e.shortcut = n.accelerator;
    e.focusable = n.focusable();
    e.enabled = n.enabled;
    e.focused = focused(n);
    e.checked = n.checked;
    e.editor = n.editor();
    e.locked = n.read_only;
    e.masked = n.masked();
    e.press = n.kind == "button" || n.kind == "link" || n.kind == "disclosure" || n.toggle();
    e.adjustable =
        n.kind == "counter" || n.kind == "slider" || n.kind == "split" || n.kind == "tabs" || n.choices();
    e.position = n.kind == "split" && splits.contains(n.key) ? splits.at(n.key) : n.position;
    if (n.kind == "split") {
        e.minimum = 1;
        e.maximum = 99;
    } else if (n.kind == "progress" && !n.value.empty()) {
        e.maximum = 100;
        e.position = std::stoi(n.value);
    } else {
        e.minimum = n.minimum;
        e.maximum = n.maximum;
        e.step = n.step;
    }
    if (e.editor && !e.masked) {
        auto& f = fields.at(n.key);
        e.value = f.draft;
        e.ranges = f.ranges;
        e.glyphs = std::move(f.visible);
        e.anchor = f.offsets.at(f.anchor);
        e.caret = f.offsets.at(f.caret);
        if (f.memory) {
            e.undo = boolean(field(*f.memory, "canUndo"));
            e.redo = boolean(field(*f.memory, "canRedo"));
        }
    } else if (n.rows)
        e.value = std::move(scroll.at(n.key).caption);
    else if (!e.masked && !n.toggle() && n.kind != "link")
        e.value = n.value;
    for (auto& option : n.options)
        if (!e.editor && option.selected)
            e.value = option.label;
    return height;
}
int Panel::arrange(const Node& n, int x, int y, int width) {
    auto& k = n.kind;
    auto& a = n.style;
    if (k == "focus")
        return 0;
    if (k == "space")
        return n.size;
    Palette c(a);
    auto color = n.enabled ? c.tone : c.muted;
    int pitch = std::max(a.font_size + 16, a.density == "compact" ? 34 : a.density == "spacious" ? 50 : 42);
    if (k == "text" || k == "live" || k == "heading")
        return paragraph({x, y, width, 0}, n.label, font(n), color, a.align, a.rtl);
    if (k == "avatar" || k == "badge" || k == "divider" || (k == "icon" && !n.strokes.empty())) {
        int w = k == "divider" ? width : preferred(n, width);
        int height = k == "divider" ? (n.label.empty() ? 1 : a.font_size + 8)
                     : k == "badge" ? font(n).size + 12
                                    : w;
        int pad = a.align == "center" ? (width - w) / 2 : (a.align == "end") != a.rtl ? width - w : 0;
        Rect r{x + pad, y, w, height};
        if (k == "icon")
            icon(n, r, color);
        else if (k == "divider") {
            int side = std::max(0, (width - (n.label.empty() ? 0 : measure(font(n), n.label) + 22)) / 2);
            box({x, y + height / 2, side, 1}, c.edge);
            box({x + width - side, y + height / 2, side, 1}, c.edge);
            label(r, n.label, font(n), c.muted, "center");
        } else {
            auto tint = k == "avatar" ? c.active : color;
            box(r, blend(c.paper, tint, 11), height / 2);
            label(r, k == "avatar" ? n.value : n.label, font(n), tint, "center");
        }
        return height;
    }
    if (k == "button" || k == "link" || n.toggle())
        return button(n, {x, y, width, pitch}, machine.caption(n), "press");
    if (k == "counter" || n.field())
        return field_row(n, x, y, width);
    if (n.rows)
        return table(n, x, y, width);
    if (n.plot) {
        plot(n, {x, y, width, n.size});
        return n.size;
    }
    if (k == "image" || k == "icon") {
        auto pixels = field(n.properties, "pixels");
        int w = static_cast<int>(pixels.shape[1].length);
        int h = static_cast<int>(pixels.shape[0].length);
        double scale = std::min({1., double(width) / w, 350. / h});
        w = std::max(1, int(scale * w));
        h = std::max(1, int(scale * h));
        paint.push_back({Draw::image, {x + (width - w) / 2, y, w, h}, clip, c.paper, 0, {}, {}, &n});
        return h;
    }
    if (k == "progress") {
        auto h = paragraph({x, y, width, 0}, machine.caption(n), font(n), c.ink, a.align, a.rtl) + 6;
        int done = n.value.empty() ? width / 3 : width * std::stoi(n.value) / 100;
        box({x, y + h, width, 9}, c.edge, 5);
        box({a.rtl ? x + width - done : x, y + h, done, 9}, c.accent, 5);
        return h + 9;
    }
    if (k == "container" && n.size < width) {
        x += (width - n.size) / 2;
        width = n.size;
    }
    bool card = k == "card" || k == "dialog" || k == "panel" || k == "callout";
    bool colored = (k == "theme" || k == "style") &&
                   (has(n.properties, "mode") ||
                    (has(n.properties, "palette") && has(field(n.properties, "palette"), "canvas")));
    auto layer = paint.size();
    int padding = card && k != "card" ? 16 : n.padding;
    int gutter = std::min(padding, std::max(0, (width - 36) / 2));
    int left = x + gutter, inner = std::max(1, width - gutter * 2);
    int h = padding;
    if (k == "disclosure") {
        h += button(n, {left, y + h, inner, pitch}, n.label, "press") + (n.checked ? a.gap : 0);
    } else if (k == "tabs")
        h += field_row(n, left, y + h, inner) + a.gap;
    else if (!n.label.empty()) {
        h +=
            paragraph({left, y + h, inner, 0}, n.label, font(n, card && k != "callout" ? "heading" : "label"),
                      k == "error" ? c.critical : color, a.align, a.rtl);
        if (!n.children.empty())
            h += a.gap;
    }
    h += children(n, left, y + h, inner);
    if (!n.hint.empty() || !n.error.empty()) {
        h += 5;
        h += paragraph({left, y + h, inner, 0}, n.error.empty() ? n.hint : n.error, font(n, "hint"),
                       n.error.empty() ? c.muted : c.critical, a.align, a.rtl);
    }
    h += padding;
    if (colored || card) {
        auto end = paint.size();
        Rect r{x, y, width, h};
        if (colored)
            box(r, c.canvas);
        else {
            if (n.variant == "raised" || k == "dialog")
                box({x, y + 3, width, h}, blend(c.canvas, c.ink, 9), a.radius);
            Color bg = k == "callout" ? blend(c.paper, c.tone, 7) : n.variant == "filled" ? c.inset : c.paper;
            box(r, n.variant == "filled" ? bg : c.edge, a.radius);
            box(r.inset(1), bg, std::max(0, a.radius - 1));
            if (k == "callout")
                box({a.rtl ? r.right() - 5 : x + 2, y + 8, 3, h - 16}, c.tone, 1);
        }
        std::rotate(paint.begin() + layer, paint.begin() + end, paint.end());
    }
    return h;
}

void Panel::present() {
    auto& view = frame->tree.visible();
    auto width = device->width, height = device->height;
    if (width <= 0 || height <= 0)
        return;
    auto c = Palette(view.style);
    bool modal = !frame->tree.modal.empty();
    int inset = width < 480 ? 12 : 20;
    view_height = std::max(1, height - inset * 2);
    int space = std::max(1, width - inset * 2);
    if (modal)
        space = std::min(space, view.size);
    int x = (width - space) / 2;
    auto layout = [&](int top) {
        clip = {0, 0, width, height};
        paint.clear();
        hits.clear();
        bars.clear();
        device->elements.clear();
        device->insertion = {};
        box(clip, modal ? blend(c.canvas, c.ink, 27) : c.canvas);
        auto h = place(view, x, top, space);
        limit = std::max(0, h + inset * 2 - height);
        return h;
    };
    int h = layout(inset - offset);
    int target = std::clamp(offset, 0, limit);
    if (reveal) {
        for (auto& hit : hits) {
            if (!focused(*hit.node))
                continue;
            auto r = focus_area(hit, view_height);
            if (r.y < inset)
                target = std::max(0, offset + r.y - inset);
            else if (r.bottom() > height - inset)
                target = std::min(limit, offset + r.bottom() + inset - height);
            break;
        }
    }
    if (modal && limit == 0) {
        offset = 0;
        layout((height - h) / 2);
    } else if (offset != target) {
        offset = target;
        layout(inset - offset);
    }
    scrollbar({}, {width - 10, 6, 10, height - 12}, offset, limit, false, c.muted);
    if (!popup.empty() && frame->tree.contains(popup))
        choices(frame->tree.find(popup));
    device->present(frame->title, paint);
    dirty = reveal = false;
}
} // namespace hap::rt::lib::ui::display
