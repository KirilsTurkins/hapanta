#include "standard/desktop/surface.hpp"

namespace hap::rt::lib::ui::display {
int Panel::button(const Node& n, Rect r, const std::string& word, const std::string& action, int index,
                  bool picked) {
    auto& a = n.style;
    auto& kind = n.kind;
    bool rtl = a.rtl, active = focused(n) && (index == -1 || picked);
    auto c = Palette(a);
    bool marked = n.toggle() || kind == "disclosure" || kind == "radioGroup";
    bool destination = has(n.properties, "current");
    int inset = n.calendar.empty() && !marked ? std::min(destination ? 12 : 6, r.w / 6) : 0;
    int side = !n.strokes.empty() && r.w > 48 ? std::min(19, r.h - 6) : 0;
    auto face = font(n);
    int prefix = marked ? (kind == "switch" ? 58 : 34) : side && !word.empty() ? side + 8 : side;
    auto lines = n.calendar.empty() ? wrap(word, face, r.w - prefix - 2 * inset) : Strings{word};
    int step = face.size + 6;
    int text_height = step * static_cast<int>(lines.size());
    if (action == "press" || action == "choose")
        r.h = std::max(r.h, text_height + 10);
    auto draw = [&](int x, int w, Color ink, const char* align) {
        int y = r.y + (r.h - text_height) / 2;
        for (auto& row : lines) {
            label({x, y, w, step}, row, face, ink, align, rtl);
            y += step;
        }
    };
    auto radius = std::min(a.radius, r.h / 2);
    auto enabled = n.available(action);
    if (active) {
        box(r.inset(-2), c.active, radius + 2);
        box(r.inset(-1), c.paper, radius + 1);
    }
    hit(n, r, action, index);
    if (marked) {
        bool on = kind == "radioGroup" ? picked : n.checked;
        bool toggle = kind == "switch";
        int h = toggle ? 24 : 18, w = toggle ? 42 : h;
        Rect mark{rtl ? r.right() - w - 6 : r.x + 6, r.y + (r.h - h) / 2, w, h};
        auto ink = enabled ? c.accent : c.muted;
        if (kind == "disclosure")
            label(mark, on ? "−" : "+", font(n), c.active, "center");
        else if (toggle) {
            box(mark, on ? ink : c.muted, 12);
            box({on != rtl ? mark.right() - 20 : mark.x + 4, mark.y + 4, 16, 16}, on ? c.on : c.paper, 8);
        } else {
            auto curve = kind == "radioGroup" ? 9 : 4;
            box(mark, on ? ink : c.muted, curve);
            if (!on)
                box(mark.inset(2), c.paper, curve - 2);
            else if (kind == "radioGroup")
                box(mark.inset(5), c.on, 4);
            else {
                line(mark.x + 4, mark.y + 9, mark.x + 8, mark.y + 13, c.on, 2);
                line(mark.x + 8, mark.y + 13, mark.x + 14, mark.y + 5, c.on, 2);
            }
        }
        draw(r.x + (rtl ? 0 : prefix), r.w - prefix, enabled ? c.ink : c.muted, "start");
        return r.h;
    }
    bool primary = picked || n.variant == "primary";
    bool quiet = n.variant == "quiet" || kind == "link";
    bool danger = n.variant == "danger" || n.variant == "critical";
    auto bg = !enabled ? c.inset : primary ? c.accent : danger ? c.critical : c.paper;
    auto ink = !enabled ? c.muted : primary ? c.on : danger ? c.danger : quiet ? c.active : c.ink;
    bool down = held == n.key && held_index == index;
    if (hover == n.key || down)
        bg = blend(bg, ink, down ? 14 : 6);
    if (!quiet || down || hover == n.key) {
        box(r, primary || danger || quiet ? bg : c.edge, radius);
        box(r.inset(1), bg, std::max(0, radius - 1));
    }
    // Navigation destinations line up by their leading edge, including
    // the icon. Mirroring keeps both marks and labels on that edge.
    int group = prefix;
    for (auto& row : lines)
        group = std::max(group, std::min(r.w - 2 * inset, prefix + measure(face, row) + 2));
    int pad = destination ? inset : (r.w - group) / 2;
    int at = rtl ? r.right() - pad - group : r.x + pad;
    if (side)
        icon(n, {rtl ? at + group - side : at, r.y + (r.h - side) / 2, side, side}, ink);
    draw(at + (rtl ? 0 : prefix), group - prefix, ink, destination ? "start" : "center");
    return r.h;
}

int Panel::field_row(const Node& n, int x, int y, int width) {
    auto& k = n.kind;
    auto& a = n.style;
    auto c = Palette(a);
    bool rtl = a.rtl;
    int pitch = std::max(a.font_size + 16, a.density == "compact" ? 34 : a.density == "spacious" ? 50 : 42);
    int h = 0;
    if (!n.label.empty()) {
        auto word = n.label;
        if (k == "slider" && boolean(option(n.properties, "showValue", flag(true))))
            word += "   " + n.value;
        h += paragraph({x, y, width, 0}, word, font(n), n.enabled ? c.ink : c.muted, a.align, rtl) + 5;
    }
    Rect r{x, y + h, width, pitch};
    if (k == "counter") {
        int side = std::min(width / 3, pitch + 8);
        button(n, {rtl ? r.right() - side : x, r.y, side, pitch}, "−", "down");
        button(n, {rtl ? x : r.right() - side, r.y, side, pitch}, "+", "up");
        label({x + side, r.y, width - 2 * side, pitch}, n.value, font(n), c.ink, "center");
        h += pitch;
    } else if (k == "slider") {
        int range = std::max(1, width - 18);
        int pos = int((int64_t(n.position) - n.minimum) * range /
                      std::max<int64_t>(1, int64_t(n.maximum) - n.minimum));
        int mid = r.y + r.h / 2;
        auto ink = n.enabled ? c.accent : c.muted;
        int left = x + 9;
        box({left, mid - 3, range, 6}, c.edge, 3);
        box({rtl ? left + range - pos : left, mid - 3, pos, 6}, ink, 3);
        Rect knob{rtl ? x + range - pos : x + pos, mid - 9, 18, 18};
        if (focused(n))
            box(knob.inset(-4), blend(c.paper, ink, 24), 13);
        box(knob, ink, 9);
        box(knob.inset(5), c.on, 4);
        hit(n, {left, r.y, range, r.h}, "slider");
        h += pitch;
    } else if (k == "tabs" || k == "radioGroup" || k == "segmented") {
        int at = 0, gap = 6, high = pitch;
        for (size_t i = 0; i < n.options.size(); ++i) {
            auto& o = n.options[i];
            int w = std::min(width, measure(font(n), o.label) + (k == "radioGroup" ? 48 : 30));
            if (at && at + w > width) {
                at = 0;
                h += high + gap;
                high = pitch;
            }
            high = std::max(high, button(n, {rtl ? x + width - at - w : x + at, y + h, w, pitch}, o.label,
                                         "choose", int(i), o.selected));
            at += w + gap;
        }
        h += high;
    } else {
        bool multi = k == "textArea", select = k == "select", arrow = select || n.suggests();
        if (multi)
            r.h = n.size * (a.font_size + 6) + 18;
        int radius = std::min(10, a.radius);
        Color edge = !n.error.empty() ? c.critical : focused(n) ? c.active : c.edge;
        box(r, edge, radius);
        box(r.inset(focused(n) ? 2 : 1), !n.enabled || n.read_only ? c.inset : c.paper,
            std::max(0, radius - 2));
        if (arrow) {
            int at = rtl ? x + 18 : r.right() - 18, mid = r.y + r.h / 2;
            line(at - 4, mid - 2, at, mid + 2, c.muted, 2);
            line(at, mid + 2, at + 4, mid - 2, c.muted, 2);
            hit(n, select ? r : Rect{at - 15, r.y, 30, pitch}, "open");
            if (popup == n.key)
                drop = r;
        }
        Rect content{x + 12 + (rtl && arrow ? 23 : 0), r.y + 5, width - 24 - (arrow ? 23 : 0), r.h - 10};
        if (select) {
            auto o =
                std::find_if(n.options.begin(), n.options.end(), [](auto& item) { return item.selected; });
            label(content, o == n.options.end() ? n.placeholder : o->label, font(n, "choice"),
                  o == n.options.end() ? c.muted : c.ink, "start", rtl);
        } else {
            text_editor(n, content);
        }
        h += r.h;
    }
    if (!n.hint.empty() || !n.error.empty())
        h += 5 + paragraph({x, y + h + 5, width, 0}, n.error.empty() ? n.hint : n.error, font(n, "hint"),
                           n.error.empty() ? c.muted : c.critical, a.align, rtl);
    return h;
}

void Panel::choices(const Node& n) {
    int count = static_cast<int>(n.options.size());
    if (!count)
        return;
    auto c = Palette(n.style);
    int pitch = std::max(32, n.style.font_size + 14);
    int rows = std::clamp(std::max(drop.y, device->height - drop.bottom()) / pitch, 1, std::min(count, 8));
    option_index = std::clamp(option_index, 0, count - 1);
    first_option =
        std::clamp(first_option, std::max(0, option_index - rows + 1), std::min(count - rows, option_index));
    int height = rows * pitch + 8;
    int top =
        drop.bottom() + height + 4 <= device->height ? drop.bottom() + 4 : std::max(0, drop.y - height - 4);
    Rect area{drop.x, top, drop.w, height};
    box(area, c.edge, 8);
    box(area.inset(1), c.paper, 7);
    for (int i = 0; i < rows; ++i) {
        Rect item{drop.x + 4, top + 4 + i * pitch, drop.w - 8, pitch};
        int index = first_option + i;
        if (index == option_index)
            box(item, c.accent, 6);
        label({item.x + 8, item.y, item.w - 16, item.h}, n.options[index].label, font(n, "choice"),
              index == option_index ? c.on : c.ink, "start", n.style.rtl);
        hit(n, item, "choose", index);
    }
}

int Panel::table(const Node& n, int x, int y, int width) {
    auto& rows = *n.rows;
    auto& a = n.style;
    auto c = Palette(a);
    int h = paragraph({x, y, width, 0}, n.label, font(n, "heading"), c.ink, a.align, a.rtl) + 6;
    const int title_height = h;
    if (n.plot) {
        plot(n, {x, y + h, width, 240});
        h += 246;
        h += paragraph({x, y + h, width, 0}, n.plot->summary, font(n, "hint"), c.muted, a.align, a.rtl) + 6;
    }
    auto& pos = scroll[n.key];
    require(rows.count <= 100000000, "use a paged view for more than 100 million rows");
    auto count = static_cast<int>(rows.count);
    pos.caption.clear();
    int pitch = std::max(28, a.font_size + 14);
    // Only the first draw picks the initial selection. Keep the keyboard
    // cursor by key on later draws, including after a sort.
    if (pos.row < 0 && !rows.selected_rows.empty()) {
        pos.row = static_cast<int>(rows.selected_rows.front());
        pos.follow = true;
        reveal = reveal || focused(n);
    }
    auto window = rule("rows", record({{"height", integer(std::max(0, view_height - title_height - 8))},
                                       {"pitch", integer(pitch)},
                                       {"count", integer(count)},
                                       {"cursor", integer(pos.row)},
                                       {"top", integer(pos.top)},
                                       {"follow", flag(pos.follow || (reveal && focused(n)))}}));
    pos.follow = false;
    pos.row = int(index(field(window, "cursor")));
    pos.page = int(index(field(window, "page")));
    pos.top = int(index(field(window, "top")));
    pos.bottom = int(index(field(window, "bottom")));
    int content = std::max(1, width - (pos.bottom ? 8 : 2));
    Rect r{x, y + h, width, (pos.page + 1) * pitch + 8};
    pos.cursor = pos.row >= pos.top && pos.row < pos.top + pos.page
                     ? Rect{x, r.y + 1 + (1 + pos.row - pos.top) * pitch, width, pitch}
                     : r;
    auto saved = clip;
    clip = clip.intersect(r);
    hit(n, {r.x, r.y - title_height, r.w, r.h + title_height}, "rows");
    if (clip.h && clip.w) {
        auto body = font(n, "rows"), title = font(n, "column");
        auto cols = rows.headings.size();
        Cells metrics;
        for (auto& s : rows.headings)
            metrics.push_back(integer(std::min(420, 22 + measure(title, s))));
        Strings align(cols, "start");
        if (has(n.properties, "columnPlan")) {
            auto result =
                apply(field(n.properties, "fitColumns"),
                      record({{"labels", list(metrics)}, {"dpi", integer(96)}, {"width", integer(content)}}),
                      machine.site);
            metrics = items(result);
            align = string_vector(field(field(n.properties, "columnPlan"), "align"));
            require(metrics.size() == cols && align.size() == cols, "invalid native column plan");
        } else if (cols) {
            for (auto& w : metrics)
                w = integer(std::max({84, int(index(w)), content / int(cols)}));
        }
        int total = 0;
        for (auto& w : metrics) {
            auto size = index(w);
            require(size > 0 && size <= 65535 && total < 100000000, "invalid native column width");
            total += int(size);
        }
        pos.right = std::max(0, total - content);
        pos.left = std::min(pos.right, pos.left);
        box(r, focused(n) ? c.active : c.edge, 6);
        box(r.inset(1), c.paper, 5);
        auto cells = [&](Rect band, const Strings& words, bool header) {
            int at = -pos.left;
            for (size_t j = 0; j < cols; ++j) {
                int w = int(index(metrics[j]));
                int left = a.rtl ? band.right() - at - w : band.x + at;
                label({left + 9, band.y, w - 18, pitch}, words.at(j), header ? title : body, c.ink, align[j],
                      a.rtl);
                at += w;
            }
        };
        Rect band{x + 1, r.y + 1, content, pitch};
        box(band, c.inset, 4);
        cells(band, rows.headings, true);
        for (int i = 0; i < pos.page && i + pos.top < count; ++i) {
            int j = pos.top + i;
            band.y += pitch;
            if (rows.selected(j))
                box(band, blend(c.paper, c.accent, 17));
            else if (i % 2)
                box(band, blend(c.paper, c.inset, 42));
            if (focused(n) && j == pos.row)
                box({band.x, band.y, 3, pitch}, c.active);
            auto values = rows.cells(j);
            // Share the painted values with the reader. A second formatter
            // call or a scan outside the loaded page would duplicate work.
            if (device->listening && j == pos.row && rows.loaded(j))
                pos.caption = string(machine.row_caption(j, rows.count, texts(rows.headings), texts(values)));
            cells(band, values, false);
            hit(n, band, "row", j);
            if (rows.expansion(j) >= 0)
                hit(n, {a.rtl ? band.right() - 42 : band.x, band.y, 42, pitch}, "expand", j);
        }
        scrollbar(n.key, {x, r.bottom() - 8, content, 8}, pos.left, pos.right, true, c.muted);
        scrollbar(n.key, {r.right() - 8, r.y + pitch, 8, pos.page * pitch}, pos.top, pos.bottom, false,
                  c.muted);
    }
    clip = saved;
    return h + r.h;
}

void Panel::plot(const Node& n, Rect r) {
    auto saved = clip;
    auto view = clip.intersect(r);
    if (!view.w || !view.h)
        return;
    clip = view;
    auto& p = *n.plot;
    auto c = Palette(n.style);
    auto ink = n.style.tone == "normal" ? c.active : c.tone;
    bool spark = n.kind == "sparkline";
    bool axes = !spark && r.w >= 280 && p.horizontal.size() == 2 && p.vertical.size() == 2;
    Rect area = r.inset(spark ? 5 : 14);
    if (axes) {
        auto f = font(n, "hint");
        area.x += 54;
        area.w -= 54;
        area.h -= 26;
        label({r.x, area.y - 12, 60, 24}, p.vertical[1], f, c.muted, "end");
        label({r.x, area.bottom() - 12, 60, 24}, p.vertical[0], f, c.muted, "end");
        label({area.x, area.bottom() + 6, area.w / 2, 24}, p.horizontal[0], f, c.muted);
        label({area.x + area.w / 2, area.bottom() + 6, area.w / 2, 24}, p.horizontal[1], f, c.muted, "end");
    }
    if (!spark) {
        for (int i : {0, 1, 2})
            box({area.x, area.y + i * area.h / 2, area.w, 1}, c.edge);
    }
    auto x = [&](int v) { return area.x + (area.w * v + 500) / 1000; };
    auto y = [&](int v) { return area.y + (area.h * v + 500) / 1000; };
    for (size_t i = 0; i < p.marks.size(); ++i) {
        auto& m = p.marks[i];
        auto tint = blend(c.paper, p.inks.empty() ? ink : rgb(p.inks.at(i)), m.shade);
        int a = x(m.x), b = y(m.y), gap = p.kind == "heatmap" ? 1 : 0;
        if (m.shape == 0)
            line(a, b, x(m.right), y(m.bottom), tint, 2);
        else if (m.shape == 1)
            box({a, b, std::max(1, x(m.right) - a - gap), std::max(1, y(m.bottom) - b - gap)}, tint);
        else
            box({a - 4, b - 4, 9, 9}, tint, 4);
    }
    for (auto& edge : p.edges)
        line(x(edge[0]), y(edge[1]), x(edge[2]), y(edge[3]), ink, spark ? 3 : 2);
    int last_x = 0, last_y = 0;
    bool join = false;
    int radius = std::min(18, area.w / (3 + 3 * int(p.samples.size())));
    for (auto& sample : p.samples) {
        if (!p.inside(sample)) {
            join = false;
            continue;
        }
        int a = area.x + int(area.w * p.x(sample.x));
        int b = area.y + int(area.h * p.y(sample.y));
        if (p.bars()) {
            int zero = area.y + int(area.h * p.y(0));
            box({a - radius, std::min(b, zero), 2 * radius + 1, std::max(1, std::abs(b - zero))}, ink);
        } else {
            if (join)
                line(last_x, last_y, a, b, ink, spark ? 3 : 2);
            if (!spark || &sample == &p.samples.back())
                box({a - 3, b - 3, 7, 7}, ink, 3);
            join = p.kind == "line";
            last_x = a;
            last_y = b;
        }
    }
    clip = saved;
}
} // namespace hap::rt::lib::ui::display
