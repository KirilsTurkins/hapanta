#include "standard/web/html.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::html {
namespace {
// Resolve the validated view and its bound actions into data. The site
// package owns presentation, including all escaping and element names.
struct Renderer {
    const Layout& layout;
    std::set<std::string> used;
    std::map<std::string, Kind> fields;
    Cells problems;
    bool heading = false;
    std::string focus;
    size_t budget = 2u << 20;
    explicit Renderer(const Layout& data) : layout(data) {}
    void consume(size_t n) {
        require(n <= budget, "HTML page exceeds content budget");
        budget -= n;
    }
    void control(Fields& props, const ui::Node& node) {
        require(!layout.actions.empty(), "unbound form control " + node.key);
        auto key = node.key;
        // The page receives no password value, including on an invalid POST.
        std::string value = node.masked() ? "" : node.value;
        auto checked = node.checked;
        // Restore drafts only for editable values. Read-only text is always
        // drawn from the request handler's model, even on a failed submission.
        if (auto draft = layout.drafts.find(key);
            !node.masked() && !node.read_only && node.enabled && draft != layout.drafts.end()) {
            if (node.toggle())
                checked = boolean(draft->second);
            else
                value = ui::plain(draft->second);
        }
        fields.emplace(key, node.kind == "numberField" || node.kind == "slider" || node.kind == "counter"
                                ? Kind::integer
                            : node.toggle() ? Kind::flag
                                            : Kind::text);
        consume(node.hint.size() + node.placeholder.size());
        props["hint"] = text(node.hint);
        props["placeholder"] = text(node.placeholder);
        props["readOnly"] = flag(node.read_only);
        if (node.kind == "textField") {
            auto fill = ui::name(node.properties, "autocomplete");
            require(fill.size() <= 32, "invalid autocomplete setting");
            props["autocomplete"] = text(fill);
        }
        if (node.kind == "slider" || node.kind == "counter") {
            props["min"] = text(std::to_string(node.minimum));
            props["max"] = text(std::to_string(node.maximum));
            props["step"] = text(std::to_string(node.step));
        }
        props["value"] = text(value);
        props["checked"] = flag(checked);
        auto error = layout.issues.find(key);
        props["error"] = text(node.error);
        if (error != layout.issues.end()) {
            props["error"] = text(error->second);
            problems.push_back(
                record({{"key", text(key)}, {"label", text(node.label)}, {"error", text(error->second)}}));
        }
        if (node.choices() || node.suggests())
            options(props, node);
    }
    void options(Fields& props, const ui::Node& node) {
        Cells choices;
        for (auto& choice : node.options) {
            consume(choice.key.size() + choice.label.size());
            choices.push_back(record({{"label", text(choice.label)}, {"key", text(choice.key)}}));
        }
        props["options"] = list(choices);
    }
    void table(Fields& props, const ui::RowSource& source) {
        auto width = source.headings.size();
        require(source.count <= 1000 && width && source.count * width <= 20000,
                "a site table needs an explicit page of at most 1000 rows and 20000 cells");
        Strings entries;
        entries.reserve(source.count * width);
        for (size_t i = 0; i < source.count; ++i) {
            for (auto& s : source.cells(i)) {
                consume(s.size());
                entries.push_back(std::move(s));
            }
        }
        props["headings"] = texts(source.headings);
        props["rows"] =
            stored(Kind::text, std::move(entries), Shape{{"", source.count, {}}, {"", width, {}}});
    }
    void outline(Fields& props, const ui::Node& node) {
        const auto& p = node.properties;
        require(!has(p, "select") && !has(p, "expand"), "site trees use browser-local expansion");
        auto nodes = field(p, "nodes");
        require(nodes.size() <= 1000, "a site tree needs at most 1000 nodes");
        // The row source has checked every edge and key, including hidden
        // branches. Pass only passive data for the site's nested markup.
        for (size_t i = 0; i < nodes.size(); ++i)
            consume(ui::name(cell(nodes, i), "label").size());
        props["nodes"] = nodes;
        props["edges"] = field(p, "edges");
        props["expanded"] = field(p, "expanded");
        props["selection"] = option(p, "selection", list(Cells{}));
    }
    void bind(Fields& props, const V& event) {
        require(event.scalar() && event.kind == Kind::record && event.get<Fields>().size() == 1,
                "a button needs a named action");
        auto key = event.get<Fields>().begin()->first;
        auto action = layout.actions.find(key);
        require(action != layout.actions.end(), "unbound action " + key);
        used.insert(key);
        props["target"] = text(action->second.target);
        props["token"] = text(action->second.token);
    }
    // Project passive values only. All element names, CSS and escaping
    // belong to the Hapanta renderer.
    V appearance(const ui::Appearance& a) {
        return record({{"family", text(a.family)},
                       {"fontSize", integer(a.font_size)},
                       {"onCritical", text(a.on_critical)},
                       {"tone", text(a.tone)},
                       {"type", text(a.type)},
                       {"mode", text(a.mode)},
                       {"justify", text(a.justify)},
                       {"align", text(a.align)},
                       {"density", text(a.density)},
                       {"radius", integer(a.radius)},
                       {"gap", integer(a.gap)},
                       {"rtl", flag(a.rtl)},
                       {"reduced", flag(a.reduced)},
                       {"ink", text(a.ink)},
                       {"canvas", text(a.canvas)},
                       {"surface", text(a.surface)},
                       {"inset", text(a.inset)},
                       {"edge", text(a.edge)},
                       {"muted", text(a.muted)},
                       {"positive", text(a.positive)},
                       {"warning", text(a.warning)},
                       {"critical", text(a.critical)},
                       {"accent", text(a.accent)},
                       {"accentInk", text(a.accent_ink)},
                       {"onAccent", text(a.on_accent)}});
    }
    V element(const ui::Node& node) {
        auto& kind = node.kind;
        consume(node.label.size() + node.value.size());
        Fields props{{"kind", text(kind)},
                     {"label", text(node.label)},
                     {"tone", text(node.style.tone)},
                     {"variant", text(node.variant)},
                     {"size", integer(node.size)},
                     {"enabled", flag(node.enabled)},
                     {"key", text(node.key)},
                     {"value", text(node.value)}};
        if (!node.strokes.empty()) {
            consume(24 * node.strokes.size());
            props["strokes"] = field(node.properties, "strokes");
        }
        if (kind == "theme" || kind == "style") {
            props["appearance"] = appearance(node.style);
            props["colored"] =
                flag(has(node.properties, "mode") ||
                     (has(node.properties, "palette") && has(field(node.properties, "palette"), "canvas")));
        }
        if (kind == "card" || kind == "container")
            props["padding"] = integer(node.padding);
        if (kind == "row" && !node.stops.empty()) {
            props["stops"] = field(node.properties, "stops");
            props["required"] = integer(node.minimum);
        }
        if (kind == "tiles") {
            props["columns"] = integer(node.columns);
            props["minimum"] = integer(node.minimum);
        }
        if (kind == "split") {
            props["position"] = integer(node.position);
            props["first"] = integer(node.minimum);
            props["second"] = integer(node.maximum);
        }
        if (kind == "link" || kind == "button")
            props["current"] = flag(boolean(option(node.properties, "current", flag(false))));
        if (kind == "scroll")
            props["extent"] = integer(node.maximum);
        if (kind == "disclosure")
            props["open"] = flag(node.checked);
        if (kind == "tabs")
            options(props, node);
        if (kind == "focus" && node.enabled) {
            require(focus.empty(), "conflicting focus intents");
            focus = string(field(node.properties, "target"));
        }
        if (kind == "heading" && node.size == 1)
            heading = true;
        if (node.field() || node.picker()) {
            if (kind == "calendar") {
                props["min"] = text(ui::name(node.properties, "earliest"));
                props["max"] = text(ui::name(node.properties, "latest"));
            } else if (kind == "timePicker") {
                props["step"] = text(std::to_string(count(field(node.properties, "seconds"))));
            } else if (kind == "colorPicker") {
                const auto& swatches = field(node.properties, "swatches");
                require(swatches.size() <= 32, "too many colour swatches");
                for (auto& s : items(swatches))
                    consume(ui::name(s, "color").size() + ui::name(s, "label").size());
                props["swatches"] = swatches;
            }
            control(props, node);
        } else if (kind == "sparkline")
            props["plot"] = coordinates(*node.plot);
        else if (kind == "tree")
            outline(props, node);
        else if (node.rows) {
            if (kind == "table" && (has(node.properties, "select") || has(node.properties, "page")))
                throw std::invalid_argument("interactive table needs an explicit page action");
            table(props, *node.rows);
            if (node.plot) {
                props["plot"] = coordinates(*node.plot);
                if (node.plot->diagram) {
                    auto sketch = field(node.properties, "sketch");
                    props["marks"] = field(sketch, "marks");
                    if (!node.plot->inks.empty())
                        props["inks"] = field(sketch, "inks");
                } else if (has(node.properties, "guides"))
                    props["guides"] = field(node.properties, "guides");
            }
        } else if (kind == "button") {
            bind(props, field(node.properties, "event"));
            props["accessible"] = text(ui::name(node.properties, "accessible"));
        } else if (kind == "counter") {
            for (auto part : {"up", "down"}) {
                Fields button{{"enabled", flag(node.enabled)}, {"variant", text("secondary")}};
                bind(button, field(node.properties, part));
                props[part] = record(std::move(button));
            }
        } else if (kind == "link")
            props["target"] = text(node.value);
        else if (kind == "icon" || kind == "image") {
            if (node.strokes.empty())
                props["pixels"] = field(node.properties, "pixels");
        } else {
            Cells contents;
            for (auto& child : node.children)
                contents.push_back(element(child));
            props["children"] = boxed(contents);
        }
        return record(std::move(props));
    }
    void check() const {
        require(used.size() == layout.actions.size(), "screen declares an absent action");
        for (auto& [key, action] : layout.actions) {
            require(action.form.size() == fields.size(), "form and controls have different keys");
            for (auto& [name, value] : action.form) {
                auto i = fields.find(name);
                require(i != fields.end() && value.scalar() &&
                            (i->second == value.kind || (i->second == Kind::integer &&
                                                         (value.kind == Kind::i32 || floating(value.kind)))),
                        "incompatible form control " + name);
            }
        }
    }
};
} // namespace
V Layout::document(const V& view, const std::string& title, const std::string& lang, Site site) {
    require(!title.empty() && title.size() <= 4096, "expected a page title");
    require(lang.size() && lang.size() <= 35 &&
                lang.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-") ==
                    lang.npos &&
                !lang.starts_with('-') && !lang.ends_with('-') && lang.find("--") == lang.npos,
            "invalid page language");
    Renderer renderer(*this);
    ui::Tree tree(view, site, true);
    auto result = renderer.element(tree.visible());
    renderer.check();
    return record({{"title", text(title)},
                   {"lang", text(lang)},
                   {"appearance", renderer.appearance(tree.visible().style)},
                   {"heading", flag(renderer.heading)},
                   {"focus", text(renderer.focus)},
                   {"accept", text(tree.initial_focus)},
                   {"tree", box(result)},
                   {"interactive", flag(!actions.empty())},
                   {"target", actions.empty() ? text("") : text(actions.begin()->second.target)},
                   {"issues", list(renderer.problems)}});
}
} // namespace hap::rt::lib::html
namespace hap::rt::lib {
HAP_STD(html,Resolve) {
    return html::Layout{}.document(field(b, "view"), string(field(b, "title")), ui::name(b, "lang", "en"),
                                   site);
}
} // namespace hap::rt::lib
