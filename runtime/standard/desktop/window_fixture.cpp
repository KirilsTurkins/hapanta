#include "standard/desktop/desktop.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::ui {
V Machine::snapshot() const {
    Cells frames;
    for (auto& f : windows) {
        Cells nodes;
        f->tree.visit([&](auto& n) {
            auto role = n.font_role("label");
            auto type = typeface(role);
            auto face = record(
                {{"role", text(std::string(role))}, {"size", integer(type.size)}, {"bold", flag(type.bold)}});
            nodes.push_back(record({{"key", text(n.key)},
                                    {"role", text(n.kind)},
                                    {"label", text(n.label)},
                                    {"caption", text(caption(n))},
                                    {"face", face},
                                    {"value", text(n.masked() ? "" : n.value)},
                                    {"readOnly", flag(n.read_only)},
                                    {"masked", flag(n.masked())},
                                    {"checked", flag(n.checked)},
                                    {"enabled", flag(n.enabled)},
                                    {"items", natural(n.rows ? n.rows->count : n.options.size())},
                                    {"description", text(n.description)},
                                    {"accelerator", text(n.accelerator)},
                                    {"gap", integer(n.style.gap)},
                                    {"tone", text(n.style.tone)},
                                    {"type", text(n.style.type)},
                                    {"mode", text(n.style.mode)},
                                    {"accent", text(n.style.accent)},
                                    {"accentInk", text(n.style.accent_ink)},
                                    {"density", text(n.style.density)},
                                    {"family", text(n.style.family)},
                                    {"fontSize", integer(n.style.font_size)},
                                    {"surface", text(n.style.surface)},
                                    {"critical", text(n.style.critical)},
                                    {"onCritical", text(n.style.on_critical)},
                                    {"justify", text(n.style.justify)},
                                    {"align", text(n.style.align)},
                                    {"radius", integer(n.style.radius)},
                                    {"reduced", flag(n.style.reduced)},
                                    {"variant", text(n.variant)},
                                    {"placeholder", text(n.placeholder)},
                                    {"rtl", flag(n.style.rtl)}}));
        });
        frames.push_back(record({{"key", text(f->key)},
                                 {"title", text(f->title)},
                                 {"size", f->size},
                                 {"minimum", f->minimum},
                                 {"nodes", list(nodes)},
                                 {"focus", text(focused.at(f->key))},
                                 {"dialog", text(f->tree.modal)}}));
    }
    Strings active;
    for (auto& job : jobs)
        if (!job->cancelled)
            active.push_back(job->key);
    return record({{"model", model},
                   {"windows", replies(frames)},
                   {"active", texts(std::move(active))},
                   {"closed", flag(windows.empty())},
                   {"revision", natural(revision)}});
}
namespace {
struct Simulated {
    Machine machine;
    std::mutex guard;
    explicit Simulated(const V& program, Site site, const Fixture& fixture)
        : machine(program, site, fixture.log) {}
    V input(const V& item) {
        context.poll();
        std::unique_lock lock(guard, std::try_to_lock);
        require(lock.owns_lock(), "window has one event queue");
        if (has(item, "complete")) {
            bool found = machine.terminal(string(field(item, "complete")));
            require(found, "unknown work key");
            return machine.snapshot();
        }
        if (item.kind == Kind::unit || machine.windows.empty())
            return machine.snapshot();
        auto frame =
            has(item, "window") ? machine.frame(string(field(item, "window"))) : machine.windows.front();
        if (has(item, "close"))
            machine.close(frame->key);
        else if (has(item, "shortcut")) {
            auto key = frame->tree.shortcut(string(field(item, "shortcut")));
            if (!key.empty())
                machine.activate(frame, frame->tree.find(key), "press");
            else
                machine.note("unbound", field(item, "shortcut"));
        } else if (has(item, "event"))
            machine.dispatch(frame->key, field(item, "event"));
        else if (has(item, "resize")) {
            auto size = field(item, "resize");
            require(count(field(size, "width")) && count(field(size, "height")), "invalid viewport size");
            machine.note("resize", size);
            machine.refresh();
        } else if (has(item, "tab"))
            machine.traverse(frame, boolean(field(item, "tab")));
        else {
            auto key = has(item, "key") ? string(field(item, "key")) : machine.focused.at(frame->key);
            auto& target = frame->tree.find(key);
            if (has(item, "focus"))
                machine.focus(frame, key);
            else if (has(item, "row")) {
                auto i = count(field(item, "row"));
                require(target.rows && i < target.rows->count, "row out of range");
                if (!target.rows->loaded(i))
                    return tag("unloaded", natural(i));
                auto columns = texts(target.rows->headings);
                auto values = texts(target.rows->cells(i));
                return record({{"key", target.rows->key(i)},
                               {"columns", columns},
                               {"cells", values},
                               {"caption", machine.row_caption(i, target.rows->count, columns, values)},
                               {"selected", flag(target.rows->selected(i))}});
            } else {
                bool handled = false;
                for (auto verb :
                     {"press", "up", "down", "change", "select", "expand", "commit", "reveal", "move"})
                    if (has(item, verb)) {
                        machine.activate(frame, target, verb, field(item, verb));
                        handled = true;
                        break;
                    }
                require(handled, "unsupported window event");
            }
        }
        return machine.snapshot();
    }
};
} // namespace
V simulate(const V& spec, Site site) {
    Fixture scope(field(spec, "config"));
    auto window = std::make_shared<Simulated>(field(spec, "program"), site, scope);
    // An escaped request keeps the lease, not the entire UI model.
    auto send = scope.verb([weak = std::weak_ptr(window)](P, P arg, Site) {
        auto owner = weak.lock();
        require(bool(owner), "borrowed capability used outside its scope");
        return owner->input(*arg);
    });
    auto result = run(field(spec, "run"), record({{"send", send}, {"inspect", send}}), site);
    window->machine.shutdown();
    return scope.observed(result);
}
} // namespace hap::rt::lib::ui
namespace hap::rt::lib {
HAP_STD(fixture,Window) {
    return ui::simulate(b, site);
}
} // namespace hap::rt::lib
