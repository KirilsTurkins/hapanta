#include "standard/desktop/views.hpp"
#include "core/columns.hpp"
#include "standard/web/http.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::ui {
namespace {
bool one_of(std::string_view key, std::initializer_list<std::string_view> values) {
    return std::find(values.begin(), values.end(), key) != values.end();
}
void builder(const V& data, const char* key) {
    auto verb = field(data, key);
    require(!verb.form && verb.kind == Kind::verb && verb.scalar(), "expected a control event builder");
}
std::string label(const V& data, const char* key) {
    auto s = string(field(data, key));
    require(!s.empty() && s.size() <= 4096 && s.find_first_not_of(" \r\n\t") != s.npos,
            "expected an accessible control label");
    return s;
}
} // namespace
// Records can be assembled without constructors. Validate coordinates
// before handing them to Win32 drawing commands or the SVG projection.
Strokes strokes(const V& paths, int grid, size_t limit, std::string_view kind) {
    require(paths.kind == Kind::integer && !paths.form && paths.shape.size() == 2 &&
                paths.shape[1].length == 4 && paths.shape[0].length <= limit,
            "invalid " + std::string(kind) + " path");
    Strokes result;
    result.reserve(paths.size() / 4);
    for (size_t i = 0; i < paths.size(); i += 4) {
        std::array<int, 4> line{};
        for (size_t j = 0; j < line.size(); ++j) {
            auto point = count(cell(paths, i + j));
            if (point > static_cast<size_t>(grid))
                throw std::invalid_argument(std::string(kind) + " coordinate outside the grid");
            line[j] = static_cast<int>(point);
        }
        result.push_back(line);
    }
    return result;
}
std::string name(const V& spec, const char* key, const char* fallback) {
    return has(spec, key) ? string(field(spec, key)) : fallback;
}
bool identifier(std::string_view key) {
    return key.size() <= 128 && !key.empty() &&
           key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") ==
               key.npos;
}
bool local_target(std::string_view path) {
    if (!http::safe_value(path))
        return false;
    try {
        (void)http::target(path);
        return true;
    } catch (const http::Reject&) {
        return false;
    }
}
void passive(const V& value, size_t depth) {
    require(depth < 96 && value.kind != Kind::opaque && value.kind != Kind::request &&
                value.kind != Kind::verb,
            "a model or event cannot store an active capability");
    if (value.form ||
        (value.kind != Kind::record && value.kind != Kind::box && value.kind != Kind::alternative))
        return;
    if (columnar(value))
        return; // the layout admits passive scalar fields only
    if (!value.scalar() || value.kind != Kind::record) {
        for (auto& item : value.get<Cells>())
            passive(item, depth + 1);
    } else
        for (auto& pair : value.get<Fields>())
            passive(pair.second, depth + 1);
}
std::string plain(const V& arg) {
    passive(arg);
    require(!arg.form, "cannot display a form as control data");
    auto data = show(arg);
    require(data.size() <= 65536 && data.find('\0') == data.npos, "control text exceeds its budget");
    return data;
}
std::string_view Node::font_role(std::string_view part) const {
    if (part == "column")
        return "label";
    if (part == "hint")
        return "caption";
    if (part == "heading")
        return "heading";
    if (kind == "heading") {
        if (size == 1)
            return "title";
        if (size == 2)
            return "heading";
        return size == 3 ? "subheading" : "label";
    }
    if (kind == "badge")
        return "badge";
    if (kind == "avatar")
        return size >= 72 ? "title" : size >= 48 ? "heading" : size < 36 ? "badge" : "label";
    if (part == "edit" || part == "choice" || part == "rows")
        return "body";
    if (field() || kind == "button" || kind == "link" || kind == "tabs" || kind == "disclosure" ||
        kind == "progress" || kind == "callout")
        return "label";
    return style.type;
}
bool Node::toggle() const {
    return kind == "checkBox" || kind == "switch";
}
bool Node::toggle_rows() const {
    return kind == "table" && has(properties, "select") &&
           boolean(option(properties, "toggleRows", flag(false)));
}
bool Node::choices() const {
    return one_of(kind, {"select", "radioGroup", "segmented"});
}
bool Node::editor() const {
    return one_of(kind, {"textField", "numberField", "dateField", "textArea", "searchField"});
}
bool Node::field() const {
    return editor() || toggle() || choices() || kind == "slider" ||
           (kind == "counter" && has(properties, "change"));
}
bool Node::available(std::string_view command) const {
    if (!enabled || kind != "counter" || !field())
        return enabled;
    if (command == "up" || command == "down")
        return boolean(option(properties, command == "up" ? "canUp" : "canDown", flag(false)));
    return true;
}
bool Node::focusable() const {
    return field() || kind == "disclosure" ||
           one_of(kind, {"button", "counter", "grid", "chart", "table", "tree", "link", "tabs", "split"});
}
Tree::Tree(const V& view, Site source, bool page) : site(source), document(page) {
    root = build(view, "0", 0, true);
    prepare();
}
Node Tree::build(const V& arg, std::string path, size_t depth, bool enabled) {
    require(depth < 64 && ++nodes <= 4096, "view exceeds depth or node budget");
    auto data = unbox(arg);
    Node node;
    auto& p = node.properties = field(data, "properties");
    auto& kind = node.kind = string(field(data, "kind"));
    node.enabled = enabled && boolean(option(p, "enabled", flag(true)));
    if (kind == "enabled")
        node.enabled = node.enabled && boolean(option(p, "value", flag(true)));
    auto id = name(p, "id");
    if (kind != "table" && kind != "tree" && has(p, "key"))
        id = string(field(p, "key"));
    if (!id.empty())
        require(identifier(id), "invalid stable view key");
    node.key = id.empty() ? "$" + path : id;
    require(controls.emplace(node.key, nullptr).second, "duplicate view key " + node.key);
    // Bound physical sizes again at the host boundary. A caller can also
    // assemble a boxed tree directly, bypassing the view constructors.
    auto dimension = [&](const char* key, int low, int high) {
        auto n = index(field(p, key));
        require(n >= low && n <= high, std::string("invalid view dimension ") + key);
        return static_cast<int>(n);
    };
    auto bounds = [&]() {
        node.minimum = dimension("min", -1000000000, 1000000000);
        node.maximum = dimension("max", node.minimum + 1, 1000000000);
        node.step = dimension("step", 1, node.maximum - node.minimum);
    };
    if ((kind == "button" || kind == "link" || kind == "icon") && has(p, "strokes")) {
        node.strokes = strokes(field(p, "strokes"), 24, 96, "icon");
        require(!node.strokes.empty(), "empty icon");
    }
    if (kind == "text" || kind == "live")
        node.label = plain(field(p, "text"));
    else if (kind == "heading" || kind == "badge") {
        node.label = label(p, "text");
        if (kind == "heading")
            node.size = dimension("level", 1, 6);
    } else if (kind == "avatar") {
        node.label = label(p, "name");
        node.value = label(p, "initials");
        node.size = dimension("size", 24, 128);
    } else if (kind == "divider")
        node.label = name(p, "label");
    else if (kind == "space")
        node.size = dimension("size", 0, 1024);
    else if (kind == "button" || kind == "link") {
        node.variant = name(p, "variant", kind == "link" ? "quiet" : "secondary");
        node.label = label(p, "label");
        if (kind == "button" || has(p, "event"))
            passive(field(p, "event"));
        if (kind == "button" && has(p, "calendarKey")) {
            node.calendar = name(p, "calendarKey");
            require(identifier(node.calendar), "expected a calendar key");
            builder(p, "move");
            node.checked = boolean(field(p, "selected"));
        }
        if (kind == "link") {
            node.value = name(p, "target");
            require(local_target(node.value), "link requires a local page target");
        }
    } else if (kind == "counter") {
        node.label = label(p, "label");
        auto count = field(p, "value");
        (void)whole(count);
        node.value = plain(count);
        passive(field(p, "up"));
        passive(field(p, "down"));
        if (node.field()) {
            require(!id.empty(), "a bound counter needs a stable key");
            builder(p, "change");
            node.hint = name(p, "hint");
            bounds();
        }
    } else if (node.field()) {
        require(!id.empty(), "fields need a stable key");
        node.label = label(p, "label");
        auto commit = kind == "numberField" || kind == "dateField";
        node.read_only = node.editor() && boolean(option(p, "readOnly", flag(false)));
        if (!node.read_only)
            builder(p, commit ? "commit" : "change");
        if (kind == "textField") {
            node.variant = name(p, "purpose", "text");
            require(one_of(node.variant, {"text", "email", "tel", "password", "url"}),
                    "invalid text field purpose");
            if (has(p, "suggestions")) {
                const auto& options = field(p, "suggestions");
                require(!node.masked() && !node.read_only && options.size() <= 256,
                        "invalid text field suggestions");
                for (auto& item : items(options)) {
                    auto word = string(item);
                    require(word.size() <= 256 && word.find_first_of("\r\n\0", 0, 3) == word.npos,
                            "invalid suggestion text");
                    node.options.push_back({word, word, false});
                }
            }
        }
        if (kind == "searchField" && has(p, "move"))
            builder(p, "move");
        node.hint = name(p, "hint");
        node.placeholder = name(p, "placeholder");
        require(node.hint.size() <= 4096 && node.placeholder.size() <= 4096, "field hint too long");
        if (kind == "textArea")
            node.size = dimension("rows", 2, 32);
        if (kind == "slider") {
            bounds();
            node.position = dimension("value", node.minimum, node.maximum);
            require((node.maximum - node.minimum) % node.step == 0 &&
                        (node.position - node.minimum) % node.step == 0 &&
                        (node.maximum - node.minimum) / node.step <= 1000000,
                    "invalid trackbar steps");
            node.value = std::to_string(node.position);
        } else if (node.toggle()) {
            node.checked = boolean(field(p, "value"));
            node.value = "true";
        } else if (node.choices()) {
            std::set<std::string> keys;
            auto selection = option(p, "selected", unit());
            if (has(selection, "selected"))
                selection = field(selection, "selected");
            if (selection.kind == Kind::text)
                node.value = string(selection);
            auto options = field(p, "items");
            if (kind != "select")
                require(options.size() > 0 && options.size() <= 128, "invalid choice group size");
            for (auto& entry : items(options)) {
                auto k = string(field(entry, "key"));
                require(!k.empty() && keys.insert(k).second, "missing or duplicate selection key");
                node.options.push_back({k, label(entry, "label"), k == node.value});
            }
            if (!keys.contains(node.value))
                node.value.clear();
        } else {
            node.value = string(field(p, commit && has(p, "draft") ? "draft" : "value"));
            require(node.value.size() <= 65536 && node.value.find('\0') == node.value.npos,
                    "invalid field text");
        }
    } else if (kind == "sparkline") {
        node.label = label(p, "label");
        node.size = dimension("height", 24, 256);
        node.plot = plot(p);
    } else if (kind == "grid" || kind == "table" || kind == "tree" || kind == "chart") {
        node.label = name(p, "title", kind == "chart" ? "Chart" : "Data");
        if (kind == "chart")
            node.plot = plot(p);
        node.rows = rows(node, site);
    } else if (kind == "progress") {
        node.label = label(p, "label");
        auto current = option(p, "value", unit());
        if (current.kind != Kind::unit) {
            require(count(current) <= 100, "progress outside 0 through 100");
            node.value = plain(current);
        }
    } else if (kind == "image" || kind == "icon") {
        bool decorative = boolean(option(p, "decorative", flag(false)));
        node.label = decorative ? "" : label(p, "alt");
        if (!node.strokes.empty()) {
            node.size = dimension("size", 12, 128);
            return node;
        }
        auto pixels = field(p, "pixels");
        require(pixels.kind == Kind::u8 && !pixels.form && pixels.shape.size() == 3 &&
                    pixels.shape[2].length == 4 && pixels.size() && pixels.size() <= 4u * 1024 * 1024 &&
                    pixels.shape[0].length <= 4096 && pixels.shape[1].length <= 4096,
                "expected bounded RGBA pixels");
    } else {
        require(one_of(kind, {"rail",       "accordion", "timePicker", "colorPicker", "calendar", "weeks",
                              "container",  "tiles",     "flow",       "breadcrumbs", "card",     "callout",
                              "disclosure", "column",    "row",        "list",        "stack",    "panel",
                              "scroll",     "split",     "tabs",       "menu",        "toolbar",  "dialog",
                              "enabled",    "error",     "live",       "focus",       "style",    "theme"}),
                "unsupported UI node " + kind);
        if (kind == "panel" || kind == "dialog" || kind == "callout")
            node.label = label(p, "title");
        else if (kind == "card") {
            node.label = name(p, "title");
            node.variant = name(p, "variant", "outline");
            node.padding = dimension("padding", 0, 128);
        } else if (kind == "container") {
            node.size = dimension("width", 128, 8192);
            node.padding = dimension("padding", 0, 128);
        } else if (kind == "tiles") {
            node.minimum = dimension("minimum", 48, 4096);
            node.columns = dimension("columns", 1, 12);
        } else if (node.picker()) {
            require(!id.empty(), kind + " needs a stable key");
            node.label = label(p, "label");
            node.value = name(p, kind == "calendar" ? "date" : "value");
            node.hint = name(p, "hint");
        } else if (kind == "disclosure") {
            require(!id.empty(), "disclosure needs a stable key");
            builder(p, "change");
            node.label = label(p, "label");
            node.checked = boolean(field(p, "open"));
        } else
            node.label = name(p, "label");
        if (kind == "dialog")
            node.size = dimension("width", 160, 2048);
        if (kind == "error")
            node.label = name(p, "message", node.label.c_str());
        if (kind == "enabled" && !node.enabled)
            node.label = name(p, "reason", node.label.c_str());
        Cells contents;
        if (has(p, "children"))
            contents = items(field(p, "children"));
        else if (has(p, "child"))
            contents.push_back(unbox(field(p, "child")));
        else if (has(p, "content"))
            contents.push_back(unbox(field(p, "content")));
        else if (kind == "split")
            contents = {field(p, "first"), field(p, "second")};
        else if (kind == "tabs") {
            builder(p, "select");
            node.value = string(field(p, "selected"));
            std::set<std::string> keys;
            for (auto& entry : items(field(p, "items"))) {
                auto key = label(entry, "key");
                require(keys.insert(key).second, "duplicate tab key");
                node.options.push_back({key, label(entry, "label"), key == node.value});
                if (document || key == node.value)
                    contents.push_back(field(entry, "content"));
            }
            require(keys.contains(node.value), "invalid tab selection");
        } else if (kind != "error")
            throw std::invalid_argument("missing view content for " + kind);
        if (document && node.picker())
            contents.clear();
        if (!document && kind == "disclosure" && !node.checked)
            contents.clear();
        if (kind == "row" && has(p, "stops")) {
            node.minimum = dimension("required", 24, 4096 * 12 * 64);
            const auto& stops = field(p, "stops");
            require(!contents.empty() && contents.size() <= 12 && stops.size() == contents.size() + 1,
                    "invalid weighted row");
            for (auto& end : items(stops)) {
                auto i = count(end);
                require(node.stops.empty() ? i == 0
                                           : (i > static_cast<size_t>(node.stops.back()) &&
                                              i <= static_cast<size_t>(node.stops.back() + 64)),
                        "invalid row track");
                node.stops.push_back(static_cast<int>(i));
            }
        }
        if (kind == "split") {
            require(contents.size() == 2, "split needs two panes");
            node.position = dimension("position", 1, 99);
            auto sizes = items(field(p, "minimum"));
            require(sizes.size() == 2 && count(sizes[0]) >= 32 && count(sizes[1]) >= 32 &&
                        count(sizes[0]) <= 4096 && count(sizes[1]) <= 4096,
                    "invalid split size");
            node.minimum = static_cast<int>(count(sizes[0]));
            node.maximum = static_cast<int>(count(sizes[1]));
        }
        if (kind == "scroll") {
            node.size = dimension("viewport", 32, 8192);
            node.maximum = dimension("extent", 32, 65536);
            node.variant = name(p, "axis");
            require(contents.size() == 1, "invalid scroll viewport");
        }
        require(contents.size() <= 4096, "too many siblings");
        for (size_t i = 0; i < contents.size(); ++i)
            node.children.push_back(
                build(contents[i], path + "." + std::to_string(i), depth + 1, node.enabled));
    }
    return node;
}
void Tree::visit(const std::function<void(const Node&)>& fn) const {
    auto walk = [&](auto& traverse, const Node& node) -> void {
        fn(node);
        for (auto& child : node.children)
            traverse(traverse, child);
    };
    walk(walk, root);
}
const Node& Tree::find(std::string_view key) const {
    auto it = controls.find(key);
    require(it != controls.end() && it->second, "unknown view key");
    return *it->second;
}
} // namespace hap::rt::lib::ui
