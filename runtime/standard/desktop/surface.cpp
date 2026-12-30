#include "standard/desktop/surface.hpp"
#include <cctype>

namespace hap::rt::lib::ui::display {
V run(const std::shared_ptr<Port>& port, const V& program, Site site) {
    auto host = connect();
    if (!host)
        return outcome("unavailable");
    Machine machine(program, site);
    std::map<std::string, std::unique_ptr<Panel>> panels;
    size_t version = 0;
    while (!machine.windows.empty()) {
        Scope scope;
        context.poll();
        if (version != machine.revision) {
            version = machine.revision;
            std::set<std::string> keep;
            for (auto& frame : machine.windows) {
                keep.insert(frame->key);
                auto& view = panels[frame->key];
                if (!view) {
                    auto native = host->open(*frame, port->hidden, field(machine.spec, "icon"));
                    if (!native)
                        return outcome("unavailable");
                    view = std::make_unique<Panel>(machine, std::move(native));
                }
                view->update(frame);
            }
            std::erase_if(panels, [&](auto& p) { return !keep.contains(p.first); });
        }
        for (auto& [key, view] : panels)
            if (view->dirty)
                view->present();
        for (auto& [key, view] : panels)
            view->device->services->pump();
        if (machine.terminal())
            continue;
        auto event = host->wait(machine.jobs.empty() ? 100 : 12);
        auto dest = panels.find(event.window);
        if (dest == panels.end() || event.type == Input::idle)
            continue;
        auto& view = *dest->second;
        if (event.type == Input::resize || event.type == Input::redraw) {
            view.dirty = true;
            if (event.type == Input::resize) {
                auto list = view.scroll.find(view.last_focus);
                if (list != view.scroll.end() && list->second.row >= 0)
                    view.reveal = true;
            }
            continue;
        }
        // An assistive action is routed through normal admission, without
        // minting a clipboard or file-picker gesture for another process.
        if (event.type == Input::access) {
            view.accessible(event);
            continue;
        }
        if (event.type == Input::move) {
            view.receive(event);
            continue;
        }
        auto permit = activate(view.device.get());
        permit->services = view.device->services;
        Gesture gesture(std::move(permit));
        if (event.type == Input::quit) {
            // A close handler can veto the request or replace the list of
            // windows. Never close a newly opened confirmation window.
            auto previous = machine.windows;
            for (auto& owner : previous) {
                if (std::any_of(machine.windows.begin(), machine.windows.end(),
                                [&](auto& item) { return item->key == owner->key; }))
                    machine.close(owner->key);
            }
        } else if (event.type == Input::close)
            machine.close(event.window);
        else
            view.receive(event);
    }
    machine.shutdown();
    return tag("closed", machine.model);
}

V Panel::rule(const std::string& verb, const V& input) const {
    return apply(field(field(machine.spec, "surface"), verb), input, machine.site);
}
void Panel::update(Frame current) {
    auto& tree = current->tree;
    if (frame && frame->tree.modal != tree.modal) {
        if (tree.modal.empty())
            offset = page_offset;
        else {
            if (frame->tree.modal.empty())
                page_offset = offset;
            offset = 0;
        }
        popup.clear();
        held.clear();
        dragging.reset();
        device->cursor(Cursor::arrow);
    }
    auto same = [&](const std::string& id) {
        return frame && frame->tree.contains(id) && tree.contains(id) &&
               frame->tree.find(id).kind == tree.find(id).kind;
    };
    if (!same(held))
        held.clear();
    if (!same(popup) || tree.find(popup).options.empty() || !tree.find(popup).enabled)
        popup.clear();
    std::erase_if(fields, [&](auto& p) { return !same(p.first); });
    std::erase_if(scroll, [&](auto& p) { return !same(p.first); });
    std::erase_if(splits, [&](auto& p) { return !same(p.first); });
    for (auto& [id, pos] : scroll) {
        auto& next = tree.find(id);
        if (next.kind != "tree" && next.kind != "table")
            continue;
        auto& before = *frame->tree.find(id).rows;
        if (pos.row >= 0 && before.loaded(pos.row)) {
            auto match = next.rows->position(before.key(pos.row));
            if (match) {
                auto moved = pos.row != static_cast<int>(*match);
                pos.row = static_cast<int>(*match);
                if (moved && machine.focused.at(current->key) == id)
                    pos.follow = reveal = true;
            } else if (!next.rows->selected_rows.empty())
                pos.row = -1;
        }
        // A re-sort must not transfer a pending click to another row.
        if (held == id && held_index >= 0 && (held_action == "row" || held_action == "expand") &&
            (!before.loaded(held_index) || next.rows->position(before.key(held_index)) != size_t(held_index)))
            held.clear();
    }
    if (dragging && !dragging->owner.empty() && !same(dragging->owner))
        dragging.reset();
    paint.clear();
    hits.clear();
    frame = std::move(current);
    frame->tree.visit([&](auto& n) {
        if (!n.editor())
            return;
        auto& f = fields[n.key];
        f.locked = n.masked() || n.read_only;
        if (f.locked)
            f.memory.reset();
        if (f.saved != n.value) {
            if (f.draft != n.value) {
                f.caret = f.anchor = 65536;
                f.trailing = false;
                f.memory.reset();
                f.width = -1;
                f.follow = true;
            }
            f.saved = f.draft = n.value;
        }
    });
    auto& target = machine.focused.at(frame->key);
    reveal = reveal || (!last_focus.empty() && target != last_focus);
    last_focus = target;
    dirty = true;
}
bool Panel::focused(const Node& n) const {
    return !n.key.empty() && machine.focused.at(frame->key) == n.key;
}
void Panel::focus(const Node& n) {
    if (n.focusable() && n.enabled) {
        machine.focus(frame, n.key);
        last_focus = n.key;
        dirty = true;
    }
}
bool Panel::send(const Node& n, std::string_view command, V value) {
    dirty = true;
    return machine.activate(frame, n, command, std::move(value));
}
Frame Panel::commit() {
    auto revision = machine.revision;
    auto id = std::exchange(editing, {});
    if (frame->tree.contains(id)) {
        auto& n = frame->tree.find(id);
        if (n.editor() && has(n.properties, "commit"))
            send(n, "commit", text(fields.at(id).draft));
    }
    if (revision == machine.revision)
        return frame;
    for (auto& current : machine.windows)
        if (current->key == frame->key && current->tree.modal == frame->tree.modal)
            return current;
    return {};
}
void Panel::choose(const Node& n, int i) {
    if (i < 0 || static_cast<size_t>(i) >= n.options.size())
        return;
    popup.clear();
    if (n.editor()) {
        edit(n, "all");
        edit(n, "insert", n.options[i].key);
    } else
        send(n, "select", text(n.options[i].key));
}
void Panel::row(const Node& n, int i, bool expand, bool select) {
    if (i < 0 || static_cast<size_t>(i) >= n.rows->count)
        return;
    auto& pos = scroll[n.key];
    pos.row = i;
    pos.follow = true;
    dirty = true;
    if (!n.rows->loaded(i))
        send(n, "reveal", natural(i));
    else if (expand && has(n.properties, "expand") && n.rows->expansion(i) >= 0)
        send(n, "expand", natural(i));
    else if (!expand && select && has(n.properties, "select"))
        send(n, "select", natural(i));
}
namespace {
int selected(const Node& n) {
    auto choice = std::find_if(n.options.begin(), n.options.end(), [](auto& o) { return o.selected; });
    return choice == n.options.end() ? 0 : static_cast<int>(choice - n.options.begin());
}
std::string chord(const Input& e) {
    std::string s = e.control ? "Ctrl+" : e.alt ? "Alt+" : "";
    if (!s.empty() && e.shift)
        s += "Shift+";
    return s + e.name;
}
} // namespace
void Panel::key(const Input& e, const Node& n) {
    auto action =
        string(rule("key", record({{"key", text(e.name)},
                                   {"kind", text(n.kind)},
                                   {"control", flag(e.control)},
                                   {"alt", flag(e.alt)},
                                   {"shift", flag(e.shift)},
                                   {"typed", flag(!e.typed.empty())},
                                   {"popup", flag(!popup.empty())},
                                   {"editor", flag(n.editor())},
                                   {"commit", flag(has(n.properties, "commit"))},
                                   {"suggests", flag(n.suggests())},
                                   {"choices", flag(n.choices() || n.kind == "tabs")},
                                   {"calendar", flag(!n.calendar.empty())},
                                   {"search", flag(n.kind == "searchField" && has(n.properties, "move"))},
                                   {"rows", flag(!!n.rows)}})));
    auto advance = [&](int pos, int low, int high, int step, int page, bool wrap = false) {
        return static_cast<int>(index(rule("advance", record({{"key", text(e.name)},
                                                              {"position", integer(pos)},
                                                              {"minimum", integer(low)},
                                                              {"maximum", integer(high)},
                                                              {"step", integer(step)},
                                                              {"page", integer(page)},
                                                              {"rtl", flag(n.style.rtl)},
                                                              {"wrap", flag(wrap)},
                                                              {"slider", flag(n.kind == "slider")}}))));
    };
    if (action == "tab") {
        popup.clear();
        if (auto current = commit(); current && machine.focused.at(current->key) == n.key)
            machine.traverse(current, e.shift);
        reveal = dirty = true;
    } else if (action == "escape" && !popup.empty()) {
        popup.clear();
        dirty = true;
    } else if (action == "shortcut" || action == "escape") {
        auto target = frame->tree.shortcut(chord(e));
        if (!target.empty())
            send(frame->tree.find(target), "press");
    } else if (action == "move") {
        auto move = e.name;
        if (move == "Left" || move == "Right")
            move = (move == "Left") != n.style.rtl ? "previous" : "next";
        else
            move[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(move[0])));
        send(n, "move", text(move));
    } else if (action == "open" && !n.options.empty()) {
        popup = n.key;
        option_index = selected(n);
        dirty = true;
    } else if (action == "pick") {
        choose(n, option_index);
    } else if (action == "option" && !n.options.empty()) {
        int i = advance(popup.empty() ? selected(n) : option_index, 0, static_cast<int>(n.options.size()) - 1,
                        1, 6, popup.empty());
        if (popup.empty())
            choose(n, i);
        else {
            option_index = i;
            dirty = true;
        }
    } else if (action == "adjust") {
        if (n.kind == "split") {
            auto [it, fresh] = splits.try_emplace(n.key, n.position);
            it->second = advance(it->second, 1, 99, 2, 5);
            dirty = true;
        } else
            send(n, "change", integer(advance(n.position, n.minimum, n.maximum, n.step, 10)));
    } else if (action == "pan") {
        auto& s = scroll[n.key];
        s.left = advance(s.left, 0, s.right, 48, 1);
        dirty = true;
    } else if (action == "page") {
        offset = advance(offset, 0, limit, 1, std::max(1, device->height - 40));
        dirty = true;
    } else if (action == "row" || action == "expand") {
        auto& view = scroll[n.key];
        if (!n.rows->count)
            return;
        reveal = true;
        if (action == "expand") {
            if (n.rows->expansion(view.row) == static_cast<int>((e.name == "Left") != n.style.rtl))
                row(n, view.row, true);
        } else
            row(n, advance(view.row, 0, static_cast<int>(n.rows->count) - 1, 1, view.page), false,
                !n.toggle_rows() || e.name == "Space" || e.name == "Enter");
    } else if (action == "commit") {
        editing.clear();
        send(n, "commit", text(fields.at(n.key).draft));
    } else if (action == "press" || action == "up" || action == "down")
        send(n, action);
    else if (n.editor() && !action.empty())
        command(n, action, e);
}

void Panel::adjust(const Node& n, int x, int width) {
    bool divider = n.kind == "split";
    auto position = rule("position", record({{"x", integer(x)},
                                             {"width", integer(width)},
                                             {"minimum", integer(divider ? 1 : n.minimum)},
                                             {"maximum", integer(divider ? 99 : n.maximum)},
                                             {"step", integer(divider ? 1 : n.step)}}));
    if (divider)
        splits[n.key] = static_cast<int>(index(position));
    else if (index(position) != n.position)
        send(n, "change", position);
}
void Panel::pointer(const Input& e, const Hit& h) {
    auto& n = *h.node;
    auto& action = h.action;
    if (action == "slider" || action == "split") {
        int x = e.x - h.rect.x;
        adjust(n, n.style.rtl ? h.rect.w - x : x, h.rect.w);
        return;
    }
    if (action == "edit" && e.type != Input::up) {
        point(n, e);
        return;
    }
    if (e.type != Input::up)
        return;
    if (action == "choose")
        choose(n, h.index);
    else if (action == "row" || action == "expand")
        row(n, h.index, action == "expand");
    else if (action == "open" && !n.options.empty()) {
        popup = popup.empty() ? n.key : "";
        option_index = selected(n);
    } else if (action == "up" || action == "down" || action == "press")
        send(n, action);
}

void Panel::scrollbar(std::string id, Rect track, int current, int range, bool horizontal, Color ink) {
    if (range <= 0)
        return;
    int length = horizontal ? track.w : track.h;
    if (length < 8)
        return;
    int size =
        std::clamp(int(int64_t(length) * length / (range + length)), std::min(16, length - 1), length - 1);
    int position = int(int64_t(std::clamp(current, 0, range)) * (length - size) / range);
    Rect thumb = track;
    if (horizontal) {
        thumb.x += position;
        thumb.w = size;
    } else {
        thumb.y += position;
        thumb.h = size;
    }
    bars.push_back({std::move(id), track, thumb, clip, horizontal});
    box(thumb.inset(2), ink, 3);
}
bool Panel::scroll_input(const Input& e) {
    if (e.type == Input::down && popup.empty()) {
        auto match = std::find_if(bars.rbegin(), bars.rend(), [&](auto& bar) {
            return bar.track.inside(e.x, e.y) && bar.clip.inside(e.x, e.y);
        });
        if (match == bars.rend())
            return false;
        dragging = *match;
        auto& thumb = match->thumb;
        if (thumb.inside(e.x, e.y))
            grab = match->horizontal ? e.x - thumb.x : e.y - thumb.y;
        else
            grab = (match->horizontal ? thumb.w : thumb.h) / 2;
    }
    if (!dragging || (e.type != Input::down && e.type != Input::drag && e.type != Input::up))
        return false;
    auto bar = *dragging;
    if (e.type == Input::up)
        dragging.reset();
    int width = bar.horizontal ? bar.track.w - bar.thumb.w : bar.track.h - bar.thumb.h;
    int x = (bar.horizontal ? e.x - bar.track.x : e.y - bar.track.y) - grab;
    auto* viewport = bar.owner.empty() ? nullptr : &scroll.at(bar.owner);
    int range = !viewport ? limit : bar.horizontal ? viewport->right : viewport->bottom;
    auto value = int(index(rule("position", record({{"x", integer(x)},
                                                    {"width", integer(width)},
                                                    {"minimum", integer(0)},
                                                    {"maximum", integer(range)},
                                                    {"step", integer(1)}}))));
    if (!viewport)
        offset = value;
    else if (bar.horizontal)
        viewport->left = value;
    else {
        viewport->top = value;
        auto& n = frame->tree.find(bar.owner);
        if (n.rows && n.rows->count && !n.rows->loaded(value))
            row(n, value, false, false);
    }
    dirty = true;
    return true;
}
void Panel::accessible(const Input& e) {
    auto& entries = device->elements;
    auto it = std::find_if(entries.begin(), entries.end(),
                           [&](auto& a) { return a.key == e.target && a.kind == e.kind; });
    if (it == entries.end() || !it->enabled || !it->focusable || !frame->tree.contains(e.target))
        return;
    auto& node = frame->tree.find(e.target);
    bool press = it->press, adjustable = it->adjustable;
    if (e.adjustment && !it->accepts(*e.adjustment))
        return;
    if (e.name == "select" &&
        (!it->editor || it->masked || !e.replacement || !it->ranges || e.ranges != it->ranges))
        return;
    if (editing != node.key && commit() != frame)
        return;
    popup.clear();
    focus(node);
    reveal = true;
    if (e.adjustment)
        adjust(node, *e.adjustment - it->minimum, it->maximum - it->minimum);
    else if (e.name == "select")
        command(node, "select", e);
    else if (e.name == "press" && press)
        send(node, "press");
    else if (adjustable && (e.name == "increment" || e.name == "decrement")) {
        bool increment = e.name == "increment";
        Input step;
        step.type = Input::key;
        if (node.kind == "split")
            step.name = increment != node.style.rtl ? "Right" : "Left";
        else if (node.kind == "counter" || node.kind == "slider")
            step.name = increment ? "Up" : "Down";
        else
            step.name = increment ? "Down" : "Up";
        key(step, node);
    }
}
void Panel::receive(const Input& e) {
    auto& tree = frame->tree;
    if (e.type == Input::key || e.type == Input::wheel)
        previous = {};
    if (scroll_input(e))
        return;
    if (e.type == Input::key) {
        auto id = machine.focused.at(frame->key);
        if (tree.contains(id))
            key(e, tree.find(id));
        else if (auto target = tree.shortcut(chord(e)); !target.empty())
            send(tree.find(target), "press");
        else if (e.name == "Tab")
            machine.traverse(frame, e.shift);
        else if (e.name == "PageDown" || e.name == "PageUp") {
            offset = std::clamp(offset + (e.name == "PageDown" ? 1 : -1) * device->height, 0, limit);
            dirty = true;
        }
        return;
    }
    auto inside = [&](const Hit& h) { return h.clip.inside(e.x, e.y) && h.rect.inside(e.x, e.y); };
    if (e.type == Input::wheel) {
        dirty = true;
        if (!popup.empty()) {
            auto& options = tree.find(popup).options;
            option_index = std::clamp(option_index + e.delta, 0, static_cast<int>(options.size()) - 1);
            return;
        }
        for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
            if (!inside(*it))
                continue;
            if (it->action == "edit") {
                auto& f = fields.at(it->node->key);
                int top = std::clamp(f.first + e.delta, 0, std::max(0, int(f.lines.size()) - f.page));
                if (f.first != top) {
                    f.first = top;
                    return;
                }
            }
            if (it->action != "scroll" && it->action != "rows")
                continue;
            auto& n = *it->node;
            auto& pos = scroll[n.key];
            bool horizontal = e.shift || (n.kind == "scroll" && n.variant == "horizontal");
            int& value = horizontal ? pos.left : pos.top;
            int by = !horizontal && n.rows ? 3 : 48;
            int next = std::clamp(value + by * e.delta, 0, horizontal ? pos.right : pos.bottom);
            if (value != next) {
                value = next;
                if (!horizontal && n.rows && !n.rows->loaded(value))
                    row(n, value, false);
                return;
            }
        }
        offset = std::clamp(offset + 60 * e.delta, 0, limit);
        return;
    }
    auto match = std::find_if(hits.rbegin(), hits.rend(), [&](auto& h) {
        if (e.type == Input::drag && !held.empty())
            return h.node->key == held && (h.action == "slider" || h.action == "split" ||
                                           (h.action == "edit" && held_action == "edit"));
        return inside(h);
    });
    if (e.type == Input::move) {
        auto shape = Cursor::arrow;
        if (match != hits.rend()) {
            auto& action = match->action;
            if (action == "edit")
                shape = Cursor::caret;
            else if (action == "split")
                shape = Cursor::divider;
            else if (action != "rows" && action != "scroll")
                shape = Cursor::hand;
        }
        device->cursor(shape);
        std::string next = match == hits.rend() ? "" : match->node->key;
        if (next != hover) {
            dirty = true;
            hover = std::move(next);
        }
        return;
    }
    if (e.type == Input::down && (match == hits.rend() || match->action != "edit"))
        previous = {};
    if (e.type == Input::down && !popup.empty() && (match == hits.rend() || match->node->key != popup)) {
        popup.clear();
        dirty = true;
    }
    if (match == hits.rend()) {
        if (e.type == Input::up) {
            held.clear();
            dirty = true;
        }
        if (e.type == Input::down)
            commit();
        return;
    }
    auto& h = *match;
    auto& n = *h.node;
    if (e.type == Input::down) {
        held = n.key;
        held_index = h.index;
        held_action = h.action;
        if (editing != n.key) {
            auto current = commit();
            if (current != frame) {
                if (!current || !current->tree.contains(n.key) || current->tree.find(n.key).kind != n.kind ||
                    !current->tree.find(n.key).enabled)
                    held.clear();
                else if (n.focusable())
                    machine.focus(current, n.key);
                return;
            }
        }
        focus(n);
        dirty = true;
        pointer(e, h);
    } else if (e.type == Input::drag && !held.empty()) {
        dirty = true;
        pointer(e, h);
    } else if (e.type == Input::up) {
        dirty = true;
        auto id = std::exchange(held, {});
        if (id == n.key && h.index == held_index && h.action == held_action)
            pointer(e, h);
    }
}
} // namespace hap::rt::lib::ui::display
