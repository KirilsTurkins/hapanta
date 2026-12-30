#include "standard/desktop/surface.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::ui::display {
const GlyphBox* Element::at(int64_t x, int64_t y) const {
    for (auto& glyph : glyphs)
        if (glyph.rect.inside(x, y))
            return &glyph;
    return nullptr;
}
const GlyphBox* Element::at(size_t offset) const {
    for (auto& glyph : glyphs)
        if (glyph.begin <= offset && offset < glyph.end)
            return &glyph;
    return nullptr;
}
Rect Element::bounds(size_t first, size_t last) const {
    Rect out{};
    for (auto& glyph : glyphs) {
        if (first >= glyph.end || last <= glyph.begin)
            continue;
        auto r = glyph.rect;
        if (!out.w)
            out = r;
        else {
            auto left = std::min(out.x, r.x), top = std::min(out.y, r.y);
            out = {left, top, std::max(out.right(), r.right()) - left,
                   std::max(out.bottom(), r.bottom()) - top};
        }
    }
    return out;
}

V Panel::edited(const Field& f, const std::string& action, const std::string& typed, bool extend) const {
    return rule("edit", record({{"key", text(action)},
                                {"insert", text(typed)},
                                {"value", text(f.draft)},
                                {"caret", integer(f.caret)},
                                {"anchor", integer(f.anchor)},
                                {"memory", f.memory.value_or(unit())},
                                {"saved", flag(f.memory.has_value())},
                                {"private", flag(f.locked)},
                                {"extend", flag(extend)}}));
}
void Panel::edit(const Node& n, std::string action, std::string typed, bool extend) {
    auto& f = fields.at(n.key);
    if (n.read_only && (action == "insert" || action == "delete" || action == "back" ||
                        action == "wordDelete" || action == "wordBack"))
        return;
    if (typed.find('\0') != typed.npos || invalid_utf8(typed) != typed.npos)
        return;
    f.goal = -1;
    f.trailing = false;
    f.follow = true;
    auto reply = edited(f, action, typed, extend);
    if (has(reply, "memory")) {
        if (draft_owner != n.key && fields.contains(draft_owner))
            fields.at(draft_owner).memory.reset();
        draft_owner = n.key;
        f.memory = field(reply, "memory");
    }
    f.caret = static_cast<int>(index(field(reply, "caret")));
    f.anchor = static_cast<int>(index(field(reply, "anchor")));
    auto draft = string(field(reply, "value"));
    dirty = true;
    if (draft != f.draft) {
        f.width = -1;
        f.draft = std::move(draft);
        if (has(n.properties, "commit"))
            editing = n.key;
        if (has(n.properties, "change"))
            send(n, "change", text(f.draft));
    }
}

// Cluster indices come from the standard text segmenter. Only pixel
// positions, determined by the current system font, belong to the display.
std::string Field::range(int start, int end) const {
    return display.substr(offsets[start], offsets[end] - offsets[start]);
}
int Field::line_at(int point) const {
    auto line = std::upper_bound(lines.begin(), lines.end(), point,
                                 [](int i, const auto& row) { return i < row.first; });
    int row = std::max(0, int(line - lines.begin()) - 1);
    if (trailing && row > 0 && point == lines[row - 1].end && point == lines[row].first)
        --row;
    return row;
}
int Field::origin(int line, bool rtl) const {
    auto extra = area.w - 1 - lines[line].width;
    return area.x + (rtl ? std::max(0, extra) : 0) - horizontal;
}
int Projection::slot(int position, bool trailing) const {
    if (position && (trailing || position == int(before.size())))
        return after.at(position - 1);
    return before.at(position);
}
int Projection::side(int glyph, bool at_left, bool& trailing) const {
    trailing = at_left == (left.at(glyph) > right.at(glyph));
    return at_left ? left[glyph] : right[glyph];
}
int Projection::hit(int x, bool& trailing, int* covered) const {
    auto iter = std::upper_bound(pixels.begin(), pixels.end(), x);
    int glyph = std::clamp(int(iter - pixels.begin()) - 1, 0, int(left.size()) - 1);
    if (covered)
        *covered = std::min(left[glyph], right[glyph]);
    return side(glyph, 2 * x < pixels[glyph] + pixels[glyph + 1], trailing);
}

void Panel::project(Field& f, const Strings& pieces) const {
    if (f.masked || ascii(f.display))
        return;
    for (auto& row : f.lines) {
        auto word = f.range(row.first, row.end);
        if (ascii(word))
            continue;
        Strings span(pieces.begin() + row.first, pieces.begin() + row.end);
        auto map = rule("project", record({{"rtl", flag(f.rtl)},
                                           {"value", text(word)},
                                           {"width", integer(row.width)},
                                           {"widths", advances(f.face, span)}}));
        if (!has(map, "text"))
            continue;
        auto& view = row.visual = std::make_unique<Projection>();
        view->text = string(field(map, "text"));
        auto read = [&](std::string key, std::vector<int>& target, size_t count) {
            auto values = field(map, key);
            require(values.size() == count, "invalid visual text map");
            target.reserve(count);
            for (size_t i = 0; i < count; ++i)
                target.push_back(int(index(cell(values, i))));
        };
        read("left", view->left, span.size());
        read("right", view->right, span.size());
        read("before", view->before, span.size());
        read("after", view->after, span.size());
        read("pixels", view->pixels, span.size() + 1);
    }
}
int Panel::advance(const Field& f, int line, int point) const {
    auto& row = f.lines[line];
    if (row.visual) {
        auto& map = *row.visual;
        return map.pixels.at(map.slot(point - row.first, f.trailing));
    }
    return measure(f.face, f.range(row.first, point));
}
int Panel::character(const Field& f, int line, int x, bool& trailing, int* covered) const {
    auto& row = f.lines[line];
    if (row.visual)
        return row.first + row.visual->hit(x, trailing, covered);
    trailing = x >= row.width;
    if (x <= 0)
        return row.first;
    if (x >= row.width)
        return row.end;
    int lo = row.first, hi = row.end;
    auto advance = [&](int pos) { return measure(f.face, f.range(row.first, pos)); };
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (advance(mid) + advance(mid + 1) <= 2 * x)
            lo = mid + 1;
        else
            hi = mid;
    }
    trailing = lo == row.end;
    return lo;
}
void Panel::text_editor(const Node& n, Rect area) {
    auto& f = fields.at(n.key);
    auto c = Palette(n.style);
    bool multi = n.kind == "textArea", rtl = n.style.rtl;
    auto face = font(n, "edit");
    area.w = std::max(2, area.w);
    f.area = area;
    hit(n, area, "edit");
    f.pitch = multi ? face.size + 6 : area.h;
    int page = std::max(1, area.h / f.pitch);
    f.follow = f.follow || f.page != page;
    f.page = page;
    if (area.w != f.width || f.face != face || f.masked != n.masked() || f.rtl != rtl) {
        f.rtl = rtl;
        f.face = face;
        f.width = area.w;
        f.masked = n.masked();
        auto pieces = string_vector(edited(f, f.masked ? "dots" : "pieces"));
        int length = int(pieces.size());
        f.caret = std::min(length, f.caret);
        f.anchor = std::min(length, f.anchor);
        f.display.clear();
        f.offsets = {0};
        f.lines.clear();
        for (auto& s : pieces) {
            f.display += s;
            f.offsets.push_back(f.display.size());
        }
        if (multi && length) {
            auto rows = rule("wrap", record({{"value", text(f.display)},
                                             {"widths", advances(face, pieces)},
                                             {"limit", integer(area.w - 1)}}));
            auto start = field(rows, "start"), stop = field(rows, "stop");
            for (size_t i = 0; i < start.size(); ++i) {
                int first = int(index(cell(start, i))), end = int(index(cell(stop, i)));
                require(first >= 0 && end <= length && end >= first, "invalid editor range");
                f.lines.push_back({first, end, measure(face, f.range(first, end))});
            }
        } else
            f.lines.push_back({0, length, measure(face, f.display)});
        project(f, pieces);
        f.ranges.reset();
        if (device->listening && !f.masked) {
            auto ranges = std::make_shared<TextRanges>();
            ranges->characters = f.offsets;
            for (auto& line : f.lines)
                ranges->lines.push_back(f.offsets.at(line.first));
            if (device->reading_segments) {
                auto bounds = rule("reading", text(f.draft));
                auto copy = [&](const char* name, auto& out) {
                    auto stops = field(bounds, name);
                    out.reserve(stops.size());
                    for (size_t i = 0; i < stops.size(); ++i)
                        out.push_back(f.offsets.at(index(cell(stops, i))));
                };
                copy("words", ranges->words);
                copy("sentences", ranges->sentences);
                copy("paragraphs", ranges->paragraphs);
            }
            f.ranges = std::move(ranges);
        }
        f.follow = true;
    }
    int at = f.line_at(f.caret);
    if (f.follow) {
        f.first = std::clamp(f.first, std::max(0, at - f.page + 1), at);
        f.first = std::min(f.first, std::max(0, int(f.lines.size()) - f.page));
        int pos = advance(f, at, f.caret);
        f.horizontal = multi ? 0 : std::clamp(f.horizontal, std::max(0, pos - area.w + 2), pos);
        f.horizontal = std::min(f.horizontal, std::max(0, f.lines[at].width - area.w + 2));
        f.follow = false;
    }
    auto saved = clip;
    clip = clip.intersect(area);
    f.visible.clear();
    if (f.display.empty())
        label({area.x, area.y, area.w, f.pitch}, n.placeholder, face, c.muted, "start", rtl);
    for (int i = f.first; i < int(f.lines.size()) && i < f.first + f.page && clip.h && clip.w; ++i) {
        auto& row = f.lines[i];
        auto top = area.y + (i - f.first) * f.pitch;
        auto left = f.origin(i, rtl);
        auto x = [&](int p) { return left + advance(f, i, p); };
        if (focused(n) && f.anchor != f.caret) {
            int begin = std::max(row.first, std::min(f.anchor, f.caret));
            int end = std::min(row.end, std::max(f.anchor, f.caret));
            auto selection = blend(c.paper, c.accent, 28);
            if (begin < end && row.visual) {
                // A logical selection may occupy disjoint screen spans.
                auto& map = *row.visual;
                for (int j = 0; j < int(map.left.size()); ++j) {
                    auto glyph = row.first + std::min(map.left[j], map.right[j]);
                    if (glyph >= begin && glyph < end)
                        box({left + map.pixels[j], top, map.pixels[j + 1] - map.pixels[j], f.pitch},
                            selection);
                }
            } else if (begin < end) {
                int a = x(begin), b = x(end);
                box({a, top, b - a, f.pitch}, selection);
            }
        }
        int first = row.first, last = row.end;
        // Bound long unbroken lines to the platform's drawable range.
        if (row.width > 16000 && !row.visual) {
            bool ignored = false;
            first = std::max(first, character(f, i, area.x - left, ignored) - 1);
            last = std::min(last, character(f, i, area.right() - left, ignored) + 1);
        }
        int start = row.visual ? left : x(first);
        if (f.ranges) {
            auto visible = [&](int glyph, int a, int b) {
                auto bounds = clip.intersect({a, top, std::max(1, b - a), f.pitch});
                if (bounds.w && bounds.h)
                    f.visible.push_back({f.offsets[glyph], f.offsets[glyph + 1], bounds});
            };
            if (row.visual) {
                auto& map = *row.visual;
                for (int j = 0; j < int(map.left.size()); ++j) {
                    int glyph = row.first + std::min(map.left[j], map.right[j]);
                    visible(glyph, left + map.pixels[j], left + map.pixels[j + 1]);
                }
            } else {
                // Measure prefixes in bounded runs. Keep system kerning
                // without repeatedly measuring an entire long line.
                int origin = start, a = start, base = first;
                for (int j = first; j < last && a < clip.right(); ++j) {
                    int b = origin + measure(face, f.range(base, j + 1));
                    visible(j, a, b);
                    a = b;
                    if (j + 1 - base == 128) {
                        base = j + 1;
                        origin = b;
                    }
                }
            }
            if (i + 1 < int(f.lines.size()) && f.lines[i + 1].first > row.end)
                visible(row.end, x(row.end), x(row.end) + 1);
        }
        auto value = row.visual && !device->native_order ? row.visual->text : f.range(first, last);
        glyphs({start, top, area.right() - start, f.pitch}, std::move(value), face,
               n.enabled ? c.ink : c.muted, rtl);
        if (focused(n) && !n.read_only && i == at) {
            auto caret = std::clamp(x(f.caret), area.x, area.right() - 1);
            device->insertion = {caret, top + 2, 1, f.pitch - 4};
            box(device->insertion, c.active);
        }
    }
    clip = saved;
}
void Panel::point(const Node& n, const Input& e) {
    auto& f = fields.at(n.key);
    if (f.lines.empty())
        return;
    int line = std::clamp(f.first + (e.y - f.area.y) / f.pitch, 0, int(f.lines.size()) - 1);
    auto x = e.x - f.origin(line, n.style.rtl);
    int covered = -1;
    f.caret = character(f, line, x, f.trailing, &covered);
    if (e.type == Input::down && !e.shift) {
        f.anchor = f.caret;
        auto delta = list({integer(e.x - previous.x), integer(e.y - previous.y)}, integer(0));
        auto presses =
            rule("clicks", record({{"count", integer(e.clicks)},
                                   {"previous", integer(previous.field == n.key ? previous.count : 0)},
                                   {"delta", delta},
                                   {"elapsed", natural(e.timestamp - previous.timestamp)}}));
        previous = {n.key, e.x, e.y, int(count(presses)), e.timestamp};
        if (previous.count >= 2) {
            // Hit testing returns the closest insertion point. For a
            // selection use the glyph under the pointer on either half.
            auto& row = f.lines[line];
            if (covered >= 0)
                f.caret = row.first + covered;
            else if (f.caret > row.first &&
                     (f.caret == row.end || measure(f.face, f.range(row.first, f.caret)) > x))
                --f.caret;
            edit(n, f.masked ? "all" : previous.count == 2 ? "selectWord" : "selectLine");
        }
    }
    f.follow = dirty = true;
    f.goal = -1;
}
void Panel::command(const Node& n, const std::string& action, const Input& e) {
    auto& f = fields.at(n.key);
    if ((action == "insert" || action == "select") && e.replacement) {
        if (e.target != n.key || (action == "insert" && n.read_only) || n.masked() || !e.ranges ||
            e.ranges != f.ranges)
            return;
        auto [begin, end] = *e.replacement;
        auto first = std::lower_bound(f.offsets.begin(), f.offsets.end(), begin);
        auto last = std::lower_bound(first, f.offsets.end(), end);
        if (first == f.offsets.end() || *first != begin || last == f.offsets.end() || *last != end)
            return;
        f.anchor = int(first - f.offsets.begin());
        f.caret = int(last - f.offsets.begin());
        if (action == "select") {
            f.trailing = false;
            f.goal = -1;
            f.follow = dirty = true;
            return;
        }
    }
    if ((action == "left" || action == "right") && !f.lines.empty()) {
        auto& row = f.lines[f.line_at(f.caret)];
        if (row.visual) {
            auto& map = *row.visual;
            bool left = action == "left";
            auto slot = map.slot(f.caret - row.first, f.trailing);
            if (!e.shift && f.caret != f.anchor && row.first <= f.anchor && f.anchor <= row.end) {
                auto other = map.slot(f.anchor - row.first, false);
                if (left == (other < slot)) {
                    f.caret = f.anchor;
                    f.trailing = false;
                }
            } else {
                int glyph = slot - int(left);
                if (glyph < 0 || glyph >= int(map.left.size()))
                    return;
                f.caret = row.first + map.side(glyph, left, f.trailing);
            }
            if (!e.shift)
                f.anchor = f.caret;
            f.goal = -1;
            f.follow = dirty = true;
            return;
        }
    }
    if (action == "copy" || action == "cut") {
        if (n.masked() || f.caret == f.anchor)
            return;
        auto value = string(edited(f, "selected"));
        auto reply = device->perform({Request::write, {}, value, 65536});
        if (reply.tag == "written" && action == "cut" && !n.read_only)
            edit(n, "delete");
    } else if (action == "paste") {
        if (n.read_only)
            return;
        auto reply = device->perform({Request::read, {}, {}, 65536});
        if (reply.tag == "read" && !reply.value.empty() && reply.value.size() <= 65536 &&
            invalid_utf8(reply.value) == reply.value.npos && reply.value.find('\0') == reply.value.npos)
            edit(n, "insert",
                 string(rule("paste",
                             record({{"value", text(reply.value)}, {"multi", flag(n.kind == "textArea")}}))));
    } else if (action == "line" && !f.lines.empty()) {
        int line = f.line_at(f.caret);
        auto& row = f.lines[line];
        if (e.name == "Home" || e.name == "End") {
            f.trailing = e.name == "End";
            f.caret = f.trailing ? row.end : row.first;
            f.goal = -1;
        } else {
            if (f.goal < 0)
                f.goal = advance(f, line, f.caret);
            int step = e.name == "PageUp" ? -f.page : e.name == "PageDown" ? f.page : e.name == "Up" ? -1 : 1;
            auto target = std::clamp(line + step, 0, int(f.lines.size()) - 1);
            f.caret = character(f, target, f.goal, f.trailing);
        }
        if (!e.shift)
            f.anchor = f.caret;
        f.follow = dirty = true;
    } else
        edit(n, action == "newline" ? "insert" : action,
             action == "newline"  ? "\n"
             : action == "insert" ? e.typed
                                  : "",
             e.shift);
}
} // namespace hap::rt::lib::ui::display
