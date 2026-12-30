#pragma once
#include "standard/data/selector.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <unordered_map>

namespace hap::rt::lib::ui {
struct RowSource {
    size_t count = 0;
    virtual bool loaded(size_t row) const {
        return row < count;
    }
    virtual std::optional<size_t> position(const V&) const {
        return {};
    }
    virtual int expansion(size_t) const {
        return -1;
    }
    Strings headings;
    virtual V key(size_t row) const = 0;
    virtual Strings cells(size_t row) const = 0;
    // Listed in display order. Only loaded rows in the current outline
    // or table page have an index the host can focus.
    std::vector<size_t> selected_rows;
    bool selected(size_t row) const {
        return std::binary_search(selected_rows.begin(), selected_rows.end(), row);
    }
    virtual ~RowSource() = default;
};
struct Point {
    double x = 0, y = 0;
    bool visible = true;
    std::string horizontal, vertical;
};
struct Mark {
    int shape, x, y, right, bottom, shade;
};
using Strokes = std::vector<std::array<int, 4>>;
Strokes strokes(const V& paths, int grid, size_t limit, std::string_view kind);
struct Plot {
    std::string kind, label, summary, x_label, y_label;
    std::vector<Point> samples;
    std::vector<Mark> marks;
    Strokes edges;
    Strings horizontal, vertical, inks;
    bool bars() const {
        return kind == "bars" || kind == "histogram";
    }
    bool diagram = false;
    bool inside(const Point& p) const {
        return p.visible && p.x >= left && p.x <= right && (bars() || (p.y >= low && p.y <= high));
    }
    double left = 0, right = 1, low = 0, high = 1;
    double x(double v) const {
        return (v - left) / (right - left);
    }
    double y(double v) const {
        return (high - std::clamp(v, low, high)) / (high - low);
    }
};
struct Choice {
    std::string key, label;
    bool selected = false;
};
struct Appearance {
    std::string justify = "start", family = "system";
    std::string tone = "normal", type = "body", align = "start", mode = "light", density = "regular";
    std::string canvas = "#f4f6fa", surface = "#ffffff", inset = "#edf1f7", ink = "#172438",
                muted = "#56667c", edge = "#d8e0eb", accent = "#3262d5", accent_ink = "#3262d5",
                on_accent = "#ffffff", positive = "#087457", warning = "#945609", critical = "#bf344c",
                on_critical = "#ffffff";
    int gap = 10, radius = 12, font_size = 16;
    bool rtl = false, reduced = false;
};
struct Node {
    Appearance style;
    std::string accelerator, description, variant, placeholder, hint, error, calendar;
    int minimum = 0, maximum = 0, step = 1, position = 0;
    int size = 0, padding = 0, columns = 0;
    std::string kind, key, label, value;
    V properties;
    std::vector<Choice> options;
    std::vector<int> stops;
    Strokes strokes;
    std::vector<Node> children;
    std::shared_ptr<RowSource> rows;
    std::shared_ptr<Plot> plot;
    bool enabled = true, checked = false, read_only = false;
    bool masked() const {
        return kind == "textField" && variant == "password";
    }
    bool suggests() const {
        return kind == "textField" && !options.empty();
    }
    std::string_view font_role(std::string_view part) const;
    bool toggle() const;
    bool toggle_rows() const;
    bool choices() const;
    bool editor() const;
    bool field() const;
    bool available(std::string_view command) const;
    // A native group whose web representation is a single form input.
    bool picker() const {
        return kind == "calendar" || kind == "colorPicker" || kind == "timePicker";
    }
    bool focusable() const;
    bool tab_stop() const {
        return enabled && focusable() && (calendar.empty() || checked);
    }
};
struct Tree {
    Node root;
    std::string modal, accept, dismiss, initial_focus;
    std::map<std::string, std::string> shortcuts;
    std::string shortcut(std::string_view chord) const;
    size_t nodes = 0;
    Site site;
    Tree(const V& view, Site source, bool document = false);
    Tree(const Tree&) = delete;
    Tree& operator=(const Tree&) = delete;
    void visit(const std::function<void(const Node&)>& fn) const;
    bool contains(std::string_view key) const {
        return controls.contains(key);
    }
    const Node& visible() const {
        return modal.empty() ? root : find(modal);
    }
    const Node& find(std::string_view key) const;

  private:
    // Populate after building the final tree. Pointers stay valid for this frame.
    std::map<std::string, Node*, std::less<>> controls;
    bool document;
    void prepare();
    Node build(const V& arg, std::string path, size_t depth, bool enabled);
};
std::shared_ptr<RowSource> rows(const Node& node, Site site);
void check_color(const std::string& value);
std::shared_ptr<Plot> plot(const V& spec);
void passive(const V& value, size_t depth = 0);
std::string plain(const V& arg);
std::string name(const V& spec, const char* key, const char* fallback = "");
bool identifier(std::string_view key);
bool local_target(std::string_view target);
} // namespace hap::rt::lib::ui
