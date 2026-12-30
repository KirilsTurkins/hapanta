#include "standard/desktop/views.hpp"

namespace hap::rt::lib::ui {
void check_color(const std::string& s) {
    require(s.size() == 7 && s[0] == '#' && s.find_first_not_of("0123456789ABCDEFabcdef", 1) == s.npos,
            "invalid UI colour");
}
namespace {
std::string color(const V& palette, const char* key, const std::string& fallback) {
    if (!has(palette, key))
        return fallback;
    auto s = string(field(palette, key));
    check_color(s);
    return s;
}
Appearance inherit(const Node& node, Appearance style) {
    if (node.kind == "theme" || node.kind == "style") {
        auto& p = node.properties;
        if (has(p, "gap")) {
            auto gap = count(field(p, "gap"));
            require(gap <= 64, "invalid view spacing");
            style.gap = static_cast<int>(gap);
        }
        if (has(p, "radius")) {
            auto radius = count(field(p, "radius"));
            require(radius <= 32, "invalid corner radius");
            style.radius = static_cast<int>(radius);
        }
        if (has(p, "fontSize")) {
            auto size = count(field(p, "fontSize"));
            require(size >= 12 && size <= 24, "invalid font size");
            style.font_size = static_cast<int>(size);
        }
        style.family = name(p, "family", style.family.c_str());
        style.tone = name(p, "tone", style.tone.c_str());
        style.type = name(p, "type", style.type.c_str());
        style.justify = name(p, "justify", style.justify.c_str());
        style.align = name(p, "align", style.align.c_str());
        style.mode = name(p, "mode", style.mode.c_str());
        style.density = name(p, "density", style.density.c_str());
        require(style.family.size() <= 16 && style.tone.size() <= 16 && style.type.size() <= 16 &&
                    style.justify.size() <= 16 && style.align.size() <= 16 && style.mode.size() <= 16 &&
                    style.density.size() <= 16,
                "invalid presentation token");
        if (has(p, "palette")) {
            auto palette = field(p, "palette");
            style.canvas = color(palette, "canvas", style.canvas);
            style.surface = color(palette, "surface", style.surface);
            style.inset = color(palette, "inset", style.inset);
            style.ink = color(palette, "ink", style.ink);
            style.muted = color(palette, "muted", style.muted);
            style.edge = color(palette, "edge", style.edge);
            style.accent = color(palette, "accent", style.accent);
            style.on_accent = color(palette, "onAccent", style.on_accent);
            auto ink = style.mode == "dark" ? "darkInk" : "lightInk";
            style.accent_ink = color(palette, "accentInk", color(palette, ink, style.accent_ink));
            style.positive = color(palette, "positive", style.positive);
            style.warning = color(palette, "warning", style.warning);
            style.critical = color(palette, "critical", style.critical);
            style.on_critical = color(palette, "onCritical", style.on_critical);
        }
        if (has(p, "direction"))
            style.rtl = name(p, "direction") == "rtl";
        if (has(p, "motion"))
            style.reduced = name(p, "motion") == "reduced";
    }
    if (node.kind == "badge" || node.kind == "callout")
        style.tone = name(node.properties, "tone", "accent");
    if (node.kind == "error")
        style.tone = "critical";
    require(style.tone.size() <= 16, "invalid tone");
    return style;
}
bool chord(std::string_view s) {
    if (s.starts_with("Ctrl+"))
        s.remove_prefix(5);
    else if (s.starts_with("Alt+"))
        s.remove_prefix(4);
    else
        return false;
    if (s.starts_with("Shift+"))
        s.remove_prefix(6);
    return s.size() == 1 && ((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= '0' && s[0] <= '9'));
}
} // namespace
// One traversal builds the command map, the modal scope and the labels
// consumed by both native controls and the deterministic test window.
void Tree::prepare() {
    std::map<std::string, std::string> errors;
    visit([&](auto& n) {
        if (n.kind != "dialog")
            return;
        require(modal.empty(), "only one dialog can be active");
        modal = n.key;
        accept = name(n.properties, "default");
        dismiss = name(n.properties, "dismiss");
        initial_focus = name(n.properties, "initialFocus");
    });
    Strings commands;
    auto configure = [&](auto& recurse, Node& node, Appearance outer, bool inside,
                         std::string description) -> void {
        const auto& p = node.properties;
        auto& kind = node.kind;
        inside |= kind == "dialog";
        node.enabled = node.enabled && (modal.empty() || inside);
        if (kind == "enabled" && !node.enabled)
            description = name(p, "reason", description.c_str());
        if (kind == "error") {
            auto target = name(p, "target");
            if (target.empty())
                description = node.label;
            else
                require(errors.emplace(target, node.label).second, "duplicate field error");
        }
        node.description = description.empty() ? node.hint : description;
        node.style = inherit(node, std::move(outer));
        controls.at(node.key) = &node;
        if (kind == "button" || kind == "link") {
            if (inside && node.enabled && kind == "button")
                commands.push_back(node.key);
            node.accelerator = name(p, "accelerator");
            if (!node.accelerator.empty()) {
                require(chord(node.accelerator), "expected a Ctrl or Alt accelerator");
                if (node.enabled)
                    require(shortcuts.emplace(node.accelerator, node.key).second,
                            "duplicate accelerator " + node.accelerator);
            }
        }
        auto child_style = node.style;
        if (kind == "callout" || kind == "error")
            child_style.tone = "normal";
        for (auto& child : node.children)
            recurse(recurse, child, child_style, inside, description);
    };
    configure(configure, root, Appearance{}, false, {});
    for (auto& [key, message] : errors) {
        auto target = controls.find(key);
        require(target != controls.end() && (target->second->field() || target->second->picker()),
                "error requires an existing field");
        target->second->error = target->second->description = message;
    }
    if (!modal.empty()) {
        require(!commands.empty(), "dialog needs an enabled button");
        auto action = [&](std::string& value, const std::string& fallback) {
            if (value.empty())
                value = fallback;
            require(std::find(commands.begin(), commands.end(), value) != commands.end(),
                    "invalid dialog action");
        };
        action(accept, commands.front());
        action(dismiss, commands.back());
        if (initial_focus.empty())
            initial_focus = accept;
        auto initial = controls.find(initial_focus);
        require(initial != controls.end() && initial->second->tab_stop(), "invalid initial dialog focus");
    }
}
std::string Tree::shortcut(std::string_view chord) const {
    if (chord == "Enter")
        return accept;
    if (chord == "Escape")
        return dismiss;
    auto found = shortcuts.find(std::string(chord));
    return found == shortcuts.end() ? "" : found->second;
}
} // namespace hap::rt::lib::ui
