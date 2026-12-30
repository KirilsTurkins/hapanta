#include "standard/desktop/desktop.hpp"

namespace hap::rt::lib::ui {
namespace {
bool contains(const std::vector<Frame>& frames, const std::string& id) {
    return std::any_of(frames.begin(), frames.end(), [&](auto& f) { return f->key == id; });
}
} // namespace
Machine::Machine(const V& program, Site location, std::shared_ptr<Journal> log)
    : spec(program), model(field(spec, "initial")), site(location), serial(truth(field(spec, "serial"))),
      trace(std::move(log)) {
    // All three system icon APIs consume the raw buffer synchronously.
    // Defend the native read even for an invalid internal descriptor.
    auto icon = field(spec, "icon");
    require(icon.kind == Kind::u8 && !icon.form && icon.size() <= 1048576 &&
                (icon.shape.size() == 1 ||
                 (icon.shape.size() == 3 && icon.shape[0].length == icon.shape[1].length &&
                  icon.shape[2].length == 4 && icon.size())),
            "invalid window icon storage");
    refresh();
}
Machine::Typeface Machine::typeface(std::string_view role) const {
    auto types = field(field(spec, "surface"), "faces");
    auto face = option(types, std::string(role), field(types, "body"));
    return {int(count(field(face, "size"))), boolean(field(face, "bold"))};
}
V Machine::row_caption(size_t index, size_t total, const V& columns, const V& cells) const {
    return apply(
        field(field(spec, "surface"), "row"),
        record(
            {{"index", natural(index)}, {"count", natural(total)}, {"columns", columns}, {"cells", cells}}),
        site);
}
std::string Machine::caption(const Node& n) const {
    if (n.accelerator.empty() && n.kind != "progress")
        return n.label;
#ifdef __APPLE__
    constexpr bool command = true;
#else
    constexpr bool command = false;
#endif
    return string(apply(field(field(spec, "surface"), "caption"),
                        record({{"kind", text(n.kind)},
                                {"label", text(n.label)},
                                {"value", text(n.value)},
                                {"shortcut", text(n.accelerator)},
                                {"command", flag(command)}}),
                        site));
}
void Machine::note(std::string event, V data) {
    if (trace)
        trace->add(std::move(event), std::move(data));
}
Frame Machine::frame(const std::string& key) const {
    for (auto& f : windows)
        if (f->key == key)
            return f;
    throw std::invalid_argument("unknown window " + key);
}
void Machine::refresh() {
    passive(model);
    std::vector<Frame> next;
    auto draw = [&](std::string key, std::string title, const V& view) {
        require(identifier(key) && !contains(next, key), "invalid or duplicate window key");
        require(!title.empty() && title.size() <= 4096, "invalid window title");
        auto w = std::make_shared<Window>(key, title, view, site);
        auto& current = focused[key];
        auto old = contains(windows, key) ? frame(key) : Frame{};
        bool opening = !w->tree.modal.empty() && (!old || old->tree.modal != w->tree.modal);
        bool closing = old && !old->tree.modal.empty() && w->tree.modal.empty();
        if (!w->tree.modal.empty())
            w->restore = !old || old->tree.modal.empty() ? current : old->restore;
        if (closing)
            current = old->restore;
        Strings available;
        std::string requested, intent, selected;
        // A date grid has one tab stop. A month change can replace the
        // focused button, so follow the selection in the same grid.
        auto calendar = old && old->tree.contains(current) ? old->tree.find(current).calendar : "";
        w->tree.visit([&](auto& node) {
            if (node.tab_stop()) {
                available.push_back(node.key);
                if (!calendar.empty() && node.calendar == calendar)
                    selected = node.key;
            }
            if (node.kind == "live") {
                w->live.emplace(node.key, node.label);
                if (old && (!old->live.contains(node.key) || old->live.at(node.key) != node.label))
                    note("announce", record({{"key", text(node.key)}, {"text", text(node.label)}}));
            }
            if (node.kind == "focus" && node.enabled) {
                require(requested.empty(), "conflicting focus intents");
                requested = string(field(node.properties, "target"));
                intent = plain(field(node.properties, "intent"));
            }
        });
        auto reachable = [&](auto& value) {
            return std::find(available.begin(), available.end(), value) != available.end();
        };
        auto prior_focus = current;
        if (opening)
            current = w->tree.initial_focus;
        else if (!selected.empty())
            current = selected;
        if (!requested.empty() && (!intents.contains(key) || intent != intents.at(key))) {
            require(reachable(requested), "invalid focus target");
            current = requested;
            intents[key] = intent;
        } else if (!reachable(current))
            current = available.empty() ? "" : available.front();
        if (current != prior_focus || closing)
            note("focus", text(current));
        next.push_back(std::move(w));
    };
    auto views = apply(field(spec, "views"), model, site);
    for (auto& view : items(views))
        draw(string(field(view, "key")), string(field(view, "title")), view);
    for (auto& old : windows)
        if (!contains(next, old->key)) {
            focused.erase(old->key);
            intents.erase(old->key);
            for (auto& job : jobs)
                if (job->window == old->key) {
                    // A later window may reuse the same identifier.
                    job->retired = true;
                    if (!job->cancelled) {
                        cancel(job->key);
                        if (trace)
                            ++trace_generation[job->key];
                    }
                }
        }
    windows = std::move(next);
    ++revision;
    if (trace)
        note("draw", natural(revision));
}
void Machine::dispatch(const std::string& window, V event) {
    context.poll();
    passive(event);
    auto input = serial ? event : record({{"window", text(window)}, {"event", event}});
    if (trace)
        note("update", input);
    auto step = run(field(spec, "step"), model, input, site);
    model = field(step, "model");
    if (!truth(field(step, "redraw"))) {
        passive(model);
        return;
    }
    if (has(step, "launch")) {
        passive(model);
        launch(window, field(step, "launch"));
    } else if (has(step, "cancel"))
        cancel(string(field(step, "cancel")));
    refresh();
}
void Machine::close(const std::string& window) {
    auto owner = frame(window);
    if (!owner->tree.modal.empty()) {
        activate(owner, owner->tree.find(owner->tree.dismiss), "press");
        return;
    }
    note("close", text(window));
    if (serial) {
        windows.clear();
        ++revision;
    } else
        dispatch(window, outcome("close"));
}
void Machine::focus(const Frame& owner, const std::string& key) {
    auto& node = owner->tree.find(key);
    require(node.focusable() && node.enabled, "requested control cannot receive focus");
    if (focused.at(owner->key) == key)
        return;
    focused[owner->key] = key;
    note("focus", text(key));
}
void Machine::traverse(const Frame& owner, bool backward) {
    Strings keys;
    owner->tree.visit([&](auto& n) {
        if (n.tab_stop())
            keys.push_back(n.key);
    });
    if (keys.empty())
        return;
    auto current = std::find(keys.begin(), keys.end(), focused.at(owner->key));
    auto index = static_cast<size_t>(current - keys.begin());
    focus(owner, keys[(index + (backward ? keys.size() - 1 : 1)) % keys.size()]);
}
bool Machine::activate(const Frame& owner, const Node& target, std::string_view command, V value) {
    if (!target.available(command)) {
        note("disabled", text(target.key));
        return false;
    }
    auto& kind = target.kind;
    auto& props = target.properties;
    if (target.focusable())
        focus(owner, target.key);
    if (target.read_only) {
        note("readOnly", text(target.key));
        return false;
    }
    V event;
    if (command == "move" && (!target.calendar.empty() || (kind == "searchField" && has(props, "move")))) {
        auto result = apply(field(props, "move"), value, site);
        if (!has(result, "event"))
            return false;
        event = field(result, "event");
    } else if (kind == "button" || kind == "link") {
        require(command == "press", "expected an activation");
        event = has(props, "event") ? field(props, "event") : tag("navigate", text(target.value));
    } else if (kind == "counter") {
        require(command == "up" || command == "down", "expected a counter direction");
        event = field(props, std::string(command));
    } else if (kind == "table" || kind == "tree") {
        auto row = count(value);
        require(row < target.rows->count, "row action outside the table");
        if (!target.rows->loaded(row)) {
            event = apply(field(props, "demand"), value, site);
        } else {
            if (command == "reveal")
                return false;
            require(command == "select" || command == "expand", "expected a row action");
            auto key = target.rows->key(row);
            event = apply(field(props, std::string(command)), key, site);
        }
    } else if (kind == "tabs" || target.choices()) {
        auto key = string(value);
        require(std::any_of(target.options.begin(), target.options.end(),
                            [&](auto& choice) { return choice.key == key; }),
                "unknown selection");
        event = apply(field(props, kind == "tabs" ? "select" : "change"), value, site);
    } else if (target.toggle() || kind == "disclosure") {
        auto checked = command == "press" ? !target.checked : boolean(value);
        event = apply(field(props, "change"), flag(checked), site);
    } else if (kind == "slider") {
        require(command == "change", "expected a slider change");
        (void)index(value);
        event = apply(field(props, "change"), value, site);
    } else if (target.editor()) {
        require(string(value).size() <= 65536, "edit exceeds byte budget");
        auto key = command == "commit" ? "commit" : "change";
        if (!has(props, key))
            return false;
        event = apply(field(props, key), value, site);
    } else
        return false;
    dispatch(owner->key, event);
    return true;
}
} // namespace hap::rt::lib::ui
