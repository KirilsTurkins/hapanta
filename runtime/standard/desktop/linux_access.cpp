#include "standard/desktop/linux_access.hpp"
#include "standard/desktop/linux_bus.hpp"
#include "standard/data/unicode.hpp"
#include <cerrno>
#include <cstdlib>

namespace hap::rt::lib::ui::display {
namespace {
using namespace linux_bus;
constexpr auto root = "/org/a11y/atspi/accessible/root";
constexpr auto none = "/org/a11y/atspi/null";
constexpr auto registry = "org.a11y.atspi.Registry";
constexpr auto accessible = "org.a11y.atspi.Accessible";
constexpr auto component = "org.a11y.atspi.Component";
constexpr auto value_api = "org.a11y.atspi.Value";
constexpr auto text_api = "org.a11y.atspi.Text";
constexpr auto action = "org.a11y.atspi.Action";
constexpr auto application = "org.a11y.atspi.Application";

// Open only the accessibility bus selected by the desktop session. A
// window must not start a screen reader or alter a user's preferences.
std::string session() {
    if (auto address = std::getenv("AT_SPI_BUS_ADDRESS"); address && *address)
        return address;
    Connection lookup;
    if (!lookup.available || lookup.open_user(&lookup.bus) < 0)
        return {};
    auto call = [&](auto target, auto object, auto iface, auto verb, auto signature, auto... args) {
        if (lookup.reply)
            lookup.reply = lookup.message_unref(lookup.reply);
        return lookup.call_method(lookup.bus, target, object, iface, verb, nullptr, &lookup.reply, signature,
                                  args...) >= 0;
    };
    int present = 0;
    const char* value = nullptr;
    if (!call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "NameHasOwner", "s",
              "org.a11y.Bus") ||
        lookup.message_read(lookup.reply, "b", &present) <= 0 || !present ||
        !call("org.a11y.Bus", "/org/a11y/bus", "org.freedesktop.DBus.Properties", "Get", "ss",
              "org.a11y.Status", "IsEnabled") ||
        lookup.message_read(lookup.reply, "v", "b", &present) <= 0 || !present ||
        !call("org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress", "") ||
        lookup.message_read(lookup.reply, "s", &value) <= 0)
        return {};
    return value;
}
// Public AT-SPI role codes. Numeric values are defined by the platform
// protocol, independent of the installed accessibility client version.
struct Role {
    unsigned code;
    const char* name;
};
Role role(const Element& e) {
    auto& k = e.kind;
    if (k == "application")
        return {75, "application"};
    if (k == "window")
        return {23, "frame"};
    if (k == "checkBox" || k == "switch")
        return {7, "check box"};
    if (k == "link")
        return {88, "link"};
    if (e.press)
        return {43, "push button"};
    if (e.masked)
        return {40, "password text"};
    if (k == "textArea")
        return {61, "text"};
    if (e.editor)
        return {79, "entry"};
    if (k == "heading")
        return {83, "heading"};
    if (k == "image" || k == "icon")
        return {27, "image"};
    if (k == "slider" || k == "split")
        return {51, "slider"};
    if (k == "counter")
        return {52, "spin button"};
    if (k == "progress")
        return {42, "progress bar"};
    if (k == "table" || k == "grid")
        return {55, "table"};
    if (k == "tree")
        return {65, "tree"};
    if (k == "chart")
        return {80, "chart"};
    if (k == "tabs")
        return {38, "page tab list"};
    if (e.adjustable)
        return {11, "combo box"};
    if (k == "live")
        return {54, "status bar"};
    return {116, "static"};
}
uint64_t states(const Element& e) {
    uint64_t bits = 1ull << 30; // visible
    if (e.showing)
        bits |= 1ull << 25;
    if (e.enabled)
        bits |= (1ull << 8) | (1ull << 24); // enabled and sensitive
    if (e.focusable && e.enabled)
        bits |= 1ull << 11;
    if (e.focused)
        bits |= 1ull << 12;
    if (e.checked)
        bits |= 1ull << 4;
    if (e.editor) {
        bits |= e.locked ? 1ull << 43 : 1ull << 7;
        bits |= e.kind == "textArea" ? 1ull << 17 : 1ull << 26;
    }
    if (e.kind == "switch" || e.kind == "checkBox")
        bits |= 1ull << 41;
    return bits;
}
// AT-SPI indexes Unicode scalars, including combining marks. Only
// selections must coincide with the editor's grapheme boundaries.
int character(const Element& e, size_t byte) {
    return int(scalar_count(std::string_view(e.value).substr(0, byte)));
}
size_t byte_at(const Element& e, int offset) {
    if (offset < 0)
        return std::string::npos;
    size_t pos = 0;
    while (offset-- > 0)
        if (scalar_at(e.value, pos) < 0)
            return std::string::npos;
    return pos;
}
struct Item {
    std::string path, parent, window;
    int index = 0;
    Element e;
    Strings children;
    template <class Emit> int interfaces(Emit emit) const {
        if (path == root)
            return emit("as", 2, accessible, application);
        if (e.numeric()) {
            if (e.adjustable)
                return emit("as", 4, accessible, component, value_api, action);
            return emit("as", 3, accessible, component, value_api);
        }
        if (e.press || e.adjustable)
            return emit("as", 3, accessible, component, action);
        if (e.ranges)
            return emit("as", 3, accessible, component, text_api);
        return emit("as", 2, accessible, component);
    }
    const char* operation(int i) const {
        if (e.press && !i)
            return "press";
        if (e.adjustable && !i)
            return "increment";
        if (e.adjustable && i == 1)
            return "decrement";
        return nullptr;
    }
};
struct Bridge final : Reader, Connection {
#define SPI(name, type, ...) type (*name)(__VA_ARGS__) = load<decltype(name)>("sd_bus_" #name)
    int (*create)(Bus**) = load<decltype(create)>("sd_bus_new");
    SPI(set_address, int, Bus*, const char*);
    SPI(set_bus_client, int, Bus*, int);
    SPI(set_method_call_timeout, int, Bus*, uint64_t);
    SPI(start, int, Bus*);
    SPI(get_unique_name, int, Bus*, const char**);
    SPI(get_fd, int, Bus*);
    SPI(add_fallback, int, Bus*, Slot**, const char*, Handler, void*);
    SPI(message_get_interface, const char*, Message*);
    SPI(message_get_member, const char*, Message*);
    SPI(reply_method_return, int, Message*, const char*, ...);
    SPI(message_new_method_return, int, Message*, Message**);
    SPI(message_new_signal, int, Bus*, Message**, const char*, const char*, const char*);
    SPI(message_append, int, Message*, const char*, ...);
    SPI(message_open_container, int, Message*, char, const char*);
    SPI(message_close_container, int, Message*);
    SPI(send, int, Bus*, Message*, uint64_t*);
    SPI(emit_signal, int, Bus*, const char*, const char*, const char*, const char*, ...);
#undef SPI
    const char* self = nullptr;
    std::string desktop, parent;
    std::deque<Input>& input;
    std::map<std::string, Item> items;
    std::map<std::string, std::string> frames;
    uint64_t serial = 0;
    int id = 0;
    explicit Bridge(std::deque<Input>& events) : input(events) {}
    bool connect(const std::string& address) {
        if (!available || !address.starts_with("unix:") || address.find(';') != address.npos ||
            create(&bus) < 0 || set_address(bus, address.c_str()) < 0 || set_bus_client(bus, 1) < 0 ||
            set_method_call_timeout(bus, 500000) < 0 || start(bus) < 0 || get_unique_name(bus, &self) < 0 ||
            add_fallback(bus, nullptr, "/org/a11y/atspi", handle, this) < 0)
            return false;
        auto& app = items[root];
        app.path = root;
        app.e.kind = "application";
        app.e.label = "Hapanta";
        app.e.enabled = app.e.showing = true;
        const char* owner;
        const char* object;
        if (call_method(bus, registry, root, "org.a11y.atspi.Socket", "Embed", nullptr, &reply, "(so)", self,
                        root) < 0 ||
            message_read(reply, "(so)", &owner, &object) <= 0)
            return false;
        desktop = owner;
        parent = object;
        return true;
    }
    int descriptor() override {
        return get_fd(bus);
    }
    void process_requests() override {
        for (int i = 0; i < 64 && process(bus, nullptr) > 0; ++i) {
        }
    }
    void changed(const Item& item, const char* event, const char* detail, int value,
                 const char* object = none) {
        emit_signal(bus, item.path.c_str(), "org.a11y.atspi.Event.Object", event, "siiva{sv}", detail, value,
                    0, "(so)", self, object, 0);
    }
    std::string fresh() {
        return "/org/a11y/atspi/accessible/a" + std::to_string(++serial);
    }
    void publish(const std::string& window, const std::string& title, Rect bounds,
                 const std::vector<Element>& elements) override {
        auto& path = frames[window];
        auto& app = items.at(root);
        bool first = path.empty();
        if (first) {
            path = fresh();
            app.children.push_back(path);
            if (frames.size() == 1)
                app.e.label = title;
        }
        auto& w = items[path];
        w.window = window;
        w.path = path;
        w.parent = root;
        w.index = int(std::find(app.children.begin(), app.children.end(), path) - app.children.begin());
        w.e.key = window;
        w.e.label = title;
        w.e.kind = "window";
        w.e.rect = bounds;
        w.e.enabled = w.e.showing = true;
        std::map<std::pair<std::string, std::string>, std::string> old;
        for (auto& child : w.children) {
            auto& e = items.at(child).e;
            old[{e.key, e.kind}] = child;
        }
        w.children.clear();
        for (auto& e : elements) {
            auto known = old.extract({e.key, e.kind});
            bool added = known.empty();
            auto key = added ? fresh() : known.mapped();
            auto& item = items[key];
            auto before = std::move(item.e);
            item.window = window;
            item.path = key;
            item.parent = path;
            item.e = e;
            item.index = int(w.children.size());
            w.children.push_back(key);
            if (added || before.label != e.label || before.value != e.value || before.help != e.help ||
                before.masked != e.masked || states(before) != states(e))
                add(item);
            if (added && !first)
                changed(w, "ChildrenChanged", "add", item.index, key.c_str());
            if (before.focused != e.focused)
                changed(item, "StateChanged", "focused", e.focused);
            if (before.checked != e.checked)
                changed(item, "StateChanged", "checked", e.checked);
            if (!added && before.label != e.label)
                changed(item, "PropertyChange", "accessible-name", 0);
            if (!added && before.value != e.value && !e.editor && !e.numeric())
                changed(item, "PropertyChange", "accessible-description", 0);
            if (!added && e.numeric() && (!before.numeric() || before.position != e.position))
                changed(item, "PropertyChange", "accessible-value", 0);
            if (!added && e.ranges) {
                if (before.value != e.value) {
                    auto announce = [&](const char* detail, const std::string& value) {
                        if (!value.empty())
                            emit_signal(bus, item.path.c_str(), "org.a11y.atspi.Event.Object", "TextChanged",
                                        "siiva{sv}", detail, 0, int(scalar_count(value)), "s", value.c_str(),
                                        0);
                    };
                    announce("delete", before.value);
                    announce("insert", e.value);
                }
                if (before.caret != e.caret || before.value != e.value)
                    changed(item, "TextCaretMoved", "", character(e, e.caret));
                if ((before.caret != before.anchor || e.caret != e.anchor) &&
                    (before.caret != e.caret || before.anchor != e.anchor || before.value != e.value))
                    changed(item, "TextSelectionChanged", "", 0);
            }
        }
        for (auto& [name, key] : old) {
            auto& item = items.at(key);
            changed(w, "ChildrenChanged", "remove", item.index, key.c_str());
            drop(key);
        }
        add(w);
        if (first)
            changed(app, "ChildrenChanged", "add", w.index, path.c_str());
    }
    void remove(const std::string& window) override {
        auto frame = frames.extract(window);
        if (!frame)
            return;
        auto& item = items.at(frame.mapped());
        auto& app = items.at(root);
        changed(app, "ChildrenChanged", "remove", item.index, item.path.c_str());
        std::erase(app.children, item.path);
        for (auto& path : item.children)
            drop(path);
        drop(frame.mapped());
        for (size_t i = 0; i < app.children.size(); ++i)
            items.at(app.children[i]).index = int(i);
    }
    std::string description(const Element& e) const {
        auto value = e.help;
        if (!e.editor && !e.masked && !e.numeric() && !e.value.empty())
            value += (value.empty() ? "" : " ") + e.value;
        // Bound cached announcements without splitting UTF-8.
        if (value.size() > 512) {
            size_t end = 512;
            while ((value[end] & 0xc0) == 0x80)
                --end;
            value.resize(end);
            value += "…";
        }
        return value;
    }
    static constexpr auto cache_path = "/org/a11y/atspi/cache";
    static constexpr auto cache_api = "org.a11y.atspi.Cache";
    static constexpr auto item_type = "((so)(so)(so)iiassusau)";
    int describe(Message* m, const Item& item) {
        auto& e = item.e;
        bool app = item.path == root;
        int rc = message_open_container(m, 'r', "(so)(so)(so)iiassusau");
        if (rc >= 0)
            rc = message_append(m, "(so)(so)(so)ii", self, item.path.c_str(), self, root,
                                app ? desktop.c_str() : self, app ? parent.c_str() : item.parent.c_str(),
                                item.index, int(item.children.size()));
        if (rc >= 0)
            rc = item.interfaces([&](auto... args) { return message_append(m, args...); });
        if (rc >= 0)
            rc = message_append(m, "susau", e.label.c_str(), role(e).code, description(e).c_str(), 2,
                                uint32_t(states(e)), uint32_t(states(e) >> 32));
        return rc < 0 ? rc : message_close_container(m);
    }
    int snapshot(Message* m) {
        Message* result = nullptr;
        int rc = message_new_method_return(m, &result);
        if (rc < 0)
            return rc;
        rc = message_open_container(result, 'a', item_type);
        for (auto& [path, item] : items)
            if (rc >= 0)
                rc = describe(result, item);
        if (rc >= 0)
            rc = message_close_container(result);
        if (rc >= 0)
            rc = send(bus, result, nullptr);
        message_unref(result);
        return rc;
    }
    void add(const Item& item) {
        Message* signal = nullptr;
        if (message_new_signal(bus, &signal, cache_path, cache_api, "AddAccessible") < 0)
            return;
        if (describe(signal, item) >= 0)
            send(bus, signal, nullptr);
        message_unref(signal);
    }
    void drop(const std::string& path) {
        emit_signal(bus, cache_path, cache_api, "RemoveAccessible", "(so)", self, path.c_str());
        items.erase(path);
    }
    static int handle(Message* m, void* context, Error*) {
        try {
            auto& out = *static_cast<Bridge*>(context);
            auto path = out.message_get_path(m);
            auto member = out.message_get_member(m);
            auto iface = out.message_get_interface(m);
            if (!path || !member || !iface)
                return 0;
            if (std::string_view(path) == cache_path && std::string_view(iface) == cache_api &&
                std::string_view(member) == "GetItems")
                return out.snapshot(m);
            auto at = out.items.find(path);
            if (at == out.items.end())
                return 0;
            return out.answer(m, at->second, iface, member);
        } catch (...) {
            return -ENOMEM;
        }
    }
    int invoke(Message* m, const Item& item, const char* operation,
               std::optional<std::pair<size_t, size_t>> selection = {}, std::optional<int> adjustment = {}) {
        bool ok = operation && input.size() < 128 && item.e.enabled && item.e.focusable;
        if (ok) {
            Input e;
            e.type = Input::access;
            e.window = item.window;
            e.target = item.e.key;
            e.kind = item.e.kind;
            e.name = operation;
            e.replacement = selection;
            e.adjustment = adjustment;
            if (selection)
                e.ranges = item.e.ranges;
            input.push_back(std::move(e));
        }
        if (adjustment)
            return ok ? reply_method_return(m, "") : -EACCES;
        return reply_method_return(m, "b", int(ok));
    }
    int read_text(Message* m, const Item& item, std::string_view member) {
        auto& e = item.e;
        auto& ranges = *e.ranges;
        auto count = int(scalar_count(e.value));
        bool selected = e.anchor != e.caret;
        auto select = [&](int start, int end) {
            auto a = byte_at(e, start), b = byte_at(e, end);
            if (!ranges.contains(a, b))
                return reply_method_return(m, "b", 0);
            return invoke(m, item, "select", std::pair{a, b});
        };
        if (member == "GetCharacterExtents" || member == "GetOffsetAtPoint" || member == "GetRangeExtents") {
            int a, b = 0;
            unsigned type;
            if (member == "GetCharacterExtents") {
                if (message_read(m, "iu", &a, &type) <= 0)
                    return -EINVAL;
            } else if (message_read(m, "iiu", &a, &b, &type) <= 0)
                return -EINVAL;
            if (type > 2)
                return -EINVAL;
            // Each accessible control is a direct child of the frame,
            // so parent and window coordinates share the same origin.
            auto origin = type == 0 ? items.at(item.parent).e.rect : Rect{};
            if (member == "GetOffsetAtPoint") {
                auto hit = e.at(int64_t(a) - origin.x, int64_t(b) - origin.y);
                return reply_method_return(m, "i", hit ? character(e, hit->begin) : -1);
            }
            Rect area{};
            if (member == "GetCharacterExtents") {
                if (auto glyph = e.at(byte_at(e, a)))
                    area = glyph->rect;
            } else if (a >= 0 && a < count && (b == -1 || b > a))
                area = e.bounds(byte_at(e, a), byte_at(e, b == -1 ? count : std::min(b, count)));
            if (area.w) {
                area.x += origin.x;
                area.y += origin.y;
            }
            return reply_method_return(m, "iiii", area.x, area.y, area.w, area.h);
        }
        if (member == "GetNSelections")
            return reply_method_return(m, "i", int(selected));
        int i, start, end;
        if (member == "GetSelection" || member == "RemoveSelection" || member == "SetSelection") {
            if (message_read(m, "i", &i) <= 0)
                return -EINVAL;
            if (member == "GetSelection") {
                if (i || !selected)
                    return reply_method_return(m, "ii", -1, -1);
                auto [a, b] = std::minmax(e.anchor, e.caret);
                return reply_method_return(m, "ii", character(e, a), character(e, b));
            }
            if (i || !selected)
                return reply_method_return(m, "b", 0);
            if (member == "RemoveSelection")
                return invoke(m, item, "select", std::pair{e.caret, e.caret});
        }
        if (member == "GetText" || member == "AddSelection" || member == "SetSelection") {
            if (message_read(m, "ii", &start, &end) <= 0)
                return -EINVAL;
            if (end == -1)
                end = count;
            if (member == "GetText") {
                if (start < 0 || start >= count || end <= start)
                    return reply_method_return(m, "s", "");
                auto a = byte_at(e, start), b = byte_at(e, std::min(end, count));
                return reply_method_return(m, "s", e.value.substr(a, b - a).c_str());
            }
            if (member == "AddSelection" && selected)
                return reply_method_return(m, "b", 0);
            return select(start, end);
        }
        if (member != "GetCharacterAtOffset" && member != "SetCaretOffset" && member != "GetStringAtOffset")
            return 0;
        if (message_read(m, "i", &i) <= 0)
            return -EINVAL;
        if (member == "SetCaretOffset")
            return select(i, i);
        auto at = byte_at(e, i);
        if (member == "GetCharacterAtOffset")
            return reply_method_return(m, "i", scalar_at(e.value, at));
        unsigned granularity;
        if (message_read(m, "u", &granularity) <= 0 || granularity > 4)
            return -EINVAL;
        if (i < 0 || i >= count)
            return reply_method_return(m, "sii", "", -1, -1);
        auto& edges = granularity == 0   ? ranges.characters
                      : granularity == 1 ? ranges.words
                      : granularity == 2 ? ranges.sentences
                      : granularity == 3 ? ranges.lines
                                         : ranges.paragraphs;
        auto it = std::upper_bound(edges.begin(), edges.end(), at);
        size_t a = it == edges.begin() ? 0 : *std::prev(it);
        size_t b = it == edges.end() ? e.value.size() : *it;
        return reply_method_return(m, "sii", e.value.substr(a, b - a).c_str(), character(e, a),
                                   character(e, b));
    }
    int answer(Message* m, const Item& item, std::string_view iface, std::string_view member) {
        auto respond = [&](auto signature, auto... args) {
            return reply_method_return(m, signature, args...);
        };
        auto& e = item.e;
        auto& children = item.children;
        bool app = item.path == root;
        auto reference = [&](const std::string& path) {
            return respond("(so)", path == none ? "" : self, path.c_str());
        };
        auto property = [&](auto signature, auto... args) { return respond("v", signature, args...); };
        if (iface == text_api && e.ranges)
            return read_text(m, item, member);
        if (app && iface == application && member == "GetApplicationBusAddress")
            return respond("s", "");
        if (iface == "org.freedesktop.DBus.Properties") {
            const char *service, *key;
            if (message_read(m, "ss", &service, &key) <= 0)
                return -EINVAL;
            std::string_view name = key;
            if (std::string_view(service) == value_api && e.numeric()) {
                if (member == "Set" && name == "CurrentValue") {
                    if (!e.adjustable || !e.enabled)
                        return -EACCES;
                    double number;
                    if (message_read(m, "v", "d", &number) <= 0 || !e.accepts(number))
                        return -EINVAL;
                    return invoke(m, item, "value", {}, int(number));
                }
                if (member != "Get")
                    return 0;
                if (name == "CurrentValue")
                    return property("d", double(e.position));
                if (name == "MinimumValue")
                    return property("d", double(e.minimum));
                if (name == "MaximumValue")
                    return property("d", double(e.maximum));
                if (name == "MinimumIncrement")
                    return property("d", double(e.step));
                if (name == "Text")
                    return property("s", std::to_string(e.position).c_str());
            }
            if (std::string_view(service) == application && app) {
                if (name == "Id" && member == "Set" && message_read(m, "v", "i", &id) > 0)
                    return respond("");
                if (member != "Get")
                    return 0;
                if (name == "Id")
                    return property("i", id);
                if (name == "ToolkitName")
                    return property("s", "Hapanta");
                if (name == "Version")
                    return property("s", "1");
                if (name == "AtspiVersion")
                    return property("s", "2.1");
            }
            if (member != "Get")
                return 0;
            if (std::string_view(service) == action && name == "NActions")
                return property("i", e.press ? 1 : e.adjustable ? 2 : 0);
            if (std::string_view(service) == text_api && e.ranges) {
                if (name == "CharacterCount")
                    return property("i", int(scalar_count(e.value)));
                if (name == "CaretOffset")
                    return property("i", character(e, e.caret));
            }
            if (std::string_view(service) != accessible)
                return 0;
            if (name == "Name")
                return property("s", e.label.c_str());
            if (name == "Description")
                return property("s", description(e).c_str());
            if (name == "AccessibleId")
                return property("s", e.key.c_str());
            if (name == "Parent")
                return property("(so)", app ? desktop.c_str() : self,
                                app ? parent.c_str() : item.parent.c_str());
            if (name == "ChildCount")
                return property("i", int(children.size()));
            if (name == "Locale")
                return property("s", "");
        } else if (iface == accessible) {
            if (member == "GetInterfaces")
                return item.interfaces(respond);
            if (member == "GetRole")
                return respond("u", role(e).code);
            if (member == "GetRoleName" || member == "GetLocalizedRoleName")
                return respond("s", role(e).name);
            if (member == "GetIndexInParent")
                return respond("i", item.index);
            if (member == "GetApplication")
                return reference(root);
            if (member == "GetState")
                return respond("au", 2, uint32_t(states(e)), uint32_t(states(e) >> 32));
            if (member == "GetRelationSet")
                return respond("a(ua(so))", 0);
            if (member == "GetAttributes")
                return respond("a{ss}", 1, "id", e.key.c_str());
            if (member == "GetChildAtIndex") {
                int i;
                if (message_read(m, "i", &i) <= 0)
                    return -EINVAL;
                return reference(i >= 0 && size_t(i) < children.size() ? children[i] : none);
            }
            if (member == "GetChildren") {
                Message* result = nullptr;
                int rc = message_new_method_return(m, &result);
                if (rc < 0)
                    return rc;
                rc = message_open_container(result, 'a', "(so)");
                for (auto& path : children)
                    if (rc >= 0)
                        rc = message_append(result, "(so)", self, path.c_str());
                if (rc >= 0)
                    rc = message_close_container(result);
                if (rc >= 0)
                    rc = send(bus, result, nullptr);
                message_unref(result);
                return rc;
            }
        } else if (iface == component && !app) {
            if (member == "GrabFocus")
                return invoke(m, item, "focus");
            auto rect = e.rect;
            if (member == "GetSize")
                return respond("ii", rect.w, rect.h);
            if (member == "GetAlpha")
                return respond("d", 1.);
            if (member == "GetLayer")
                return respond("u", e.kind == "window" ? 7u : 3u);
            int x = 0, y = 0;
            if (member == "Contains" || member == "GetAccessibleAtPoint") {
                if (message_read(m, "ii", &x, &y) <= 0)
                    return -EINVAL;
            } else if (member != "GetPosition" && member != "GetExtents")
                return 0;
            unsigned type = 0;
            if (message_read(m, "u", &type) <= 0 || type > 2)
                return -EINVAL;
            int left = 0, top = 0;
            if (type == 0 && e.kind != "window") {
                auto& w = items.at(item.parent).e.rect;
                left = w.x;
                top = w.y;
                rect.x += w.x;
                rect.y += w.y;
            } else if (type == 0) {
                left = rect.x;
                top = rect.y;
            } else if (e.kind == "window")
                rect.x = rect.y = 0;
            if (member == "GetPosition")
                return respond("ii", rect.x, rect.y);
            if (member == "GetExtents")
                return respond("(iiii)", rect.x, rect.y, rect.w, rect.h);
            if (member == "Contains")
                return respond("b", int(rect.inside(x, y)));
            for (auto i = children.rbegin(); i != children.rend(); ++i) {
                auto& entry = items.at(*i).e;
                if (entry.showing && entry.rect.inside(int64_t(x) - left, int64_t(y) - top))
                    return reference(*i);
            }
            return reference(none);
        } else if (iface == action && (e.press || e.adjustable)) {
            if (member == "GetActions") {
                if (e.press)
                    return respond("a(sss)", 1, "press", e.label.c_str(), e.shortcut.c_str());
                return respond("a(sss)", 2, "increment", e.label.c_str(), "", "decrement", e.label.c_str(),
                               "");
            }
            int i;
            if (message_read(m, "i", &i) <= 0 || !item.operation(i))
                return -EINVAL;
            if (member == "DoAction")
                return invoke(m, item, item.operation(i));
            if (member == "GetName" || member == "GetLocalizedName")
                return respond("s", item.operation(i));
            if (member == "GetDescription")
                return respond("s", e.label.c_str());
            if (member == "GetKeyBinding")
                return respond("s", e.shortcut.c_str());
        }
        return 0;
    }
};
} // namespace
std::unique_ptr<Reader> screen_reader(std::deque<Input>& input) {
    auto address = session();
    if (address.empty())
        return {};
    auto reader = std::make_unique<Bridge>(input);
    if (!reader->connect(address))
        return {};
    return reader;
}
} // namespace hap::rt::lib::ui::display
