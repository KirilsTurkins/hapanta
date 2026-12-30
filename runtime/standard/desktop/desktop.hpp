#pragma once
#include "standard/desktop/interaction.hpp"
#include "standard/application/lifecycle.hpp"
#include "standard/desktop/views.hpp"

#include <thread>
#include <deque>

namespace hap::rt::lib::ui {
struct Window {
    std::string key, title;
    Tree tree;
    V size, minimum;
    bool centered;
    std::string restore;
    std::map<std::string, std::string> live;
    Window(std::string id, std::string name, const V& spec, Site source)
        : key(std::move(id)), title(std::move(name)), tree(field(spec, "view"), source),
          size(field(spec, "size")), minimum(field(spec, "minimum")),
          centered(has(spec, "centered") && truth(field(spec, "centered"))) {}
};
using Frame = std::shared_ptr<Window>;
struct Job {
    std::string key, window;
    size_t generation = 0;
    V task, done, result;
    std::atomic<bool> complete{};
    bool cancelled = false, retired = false;
    std::stop_source stop;
    std::jthread worker;
    void execute();
};
struct Machine {
    struct Typeface {
        int size;
        bool bold;
    };
    Typeface typeface(std::string_view role) const;
    std::string caption(const Node& n) const;
    V row_caption(size_t index, size_t total, const V& columns, const V& cells) const;
    V spec, model;
    Site site;
    bool serial;
    size_t revision = 0;
    std::vector<Frame> windows;
    std::shared_ptr<Journal> trace;
    std::deque<std::shared_ptr<Job>> jobs;
    // Only the bounded fixture trace publishes per-key generation numbers.
    std::map<std::string, size_t> trace_generation;
    std::map<std::string, std::string> focused, intents;
    Machine(const V& program, Site location, std::shared_ptr<Journal> log = {});
    ~Machine();
    Machine(const Machine&) = delete;
    void shutdown();
    void cancel(std::string key);
    void launch(const std::string& window, const V& description);
    bool terminal(const std::string& key = {});
    void note(std::string event, V data = unit());
    void refresh();
    Frame frame(const std::string& key) const;
    void dispatch(const std::string& window, V event);
    void close(const std::string& window);
    bool activate(const Frame& owner, const Node& target, std::string_view command, V value = {});
    void focus(const Frame& owner, const std::string& key);
    void traverse(const Frame& owner, bool backward);
    V snapshot() const;
};
struct Port final : Opaque {
    std::atomic<bool> busy{};
    bool hidden = false;
};
} // namespace hap::rt::lib::ui
