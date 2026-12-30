#include "standard/desktop/views.hpp"
#include "standard/data/codec.hpp"

#include <unordered_set>

namespace hap::rt::lib::ui {
namespace {
struct Grid final : RowSource {
    V cells_, labels;
    explicit Grid(const V& data) : cells_(field(data, "cells")), labels(field(data, "labels")) {
        require(cells_.shape.size() == 2 && !cells_.form, "grid requires a matrix");
        require(!labels.form && labels.kind == Kind::text && labels.shape.size() == 1 &&
                    labels.shape.front() == cells_.shape.front(),
                "grid labels must match the leading axis");
        count = labels.size();
        auto width = cells_.shape[1].length;
        require(width <= 512, "grid has too many columns");
        headings.push_back(name(data, "heading", "Row"));
        if (has(data, "headings")) {
            auto values = string_vector(field(data, "headings"));
            require(values.size() == width, "grid headings do not match columns");
            headings.insert(headings.end(), values.begin(), values.end());
        } else
            for (size_t i = 0; i < width; ++i)
                headings.push_back(std::to_string(i + 1));
    }
    V key(size_t row) const override {
        return natural(row);
    }
    Strings cells(size_t row) const override {
        Strings result{labels.get<Strings>().at(row)};
        auto n = cells_.shape[1].length;
        for (size_t j = 0; j < n; ++j)
            result.push_back(plain(cell(cells_, n * row + j)));
        return result;
    }
};
std::string stable(const V& key) {
    require(comparable(key), "expected a stable comparable key");
    return std::to_string(int(key.kind)) + "." + ordered_key(key);
}
struct Table final : RowSource {
    V data;
    std::string id;
    Cells sources;
    size_t begin = 0;
    std::unordered_map<std::string, size_t> positions;
    Site site;
    Table(const V& props, Site source)
        : data(field(props, "rows")), id(selector(field(props, "key"))), site(source) {
        vector_data(data);
        count = data.size();
        if (has(props, "page")) {
            auto page = field(props, "page");
            begin = rt::count(field(page, "start"));
            count = rt::count(field(page, "total"));
            require(begin <= count && count <= 100000000 && data.size() <= count - begin &&
                        field(props, "demand").kind == Kind::verb,
                    "invalid table page");
            passive(field(page, "generation"));
        }
        for (auto& col : items(field(props, "columns"))) {
            auto title = name(col, "heading");
            require(!title.empty(), "expected a column heading");
            headings.push_back(title);
            auto display = has(col, "value") ? field(col, "value") : field(col, "format");
            if (display.kind != Kind::verb)
                display = text(selector(display));
            sources.push_back(display);
        }
        require(sources.size() && sources.size() <= 512, "invalid table column count");
        std::unordered_set<std::string> selected_keys;
        if (has(props, "selection"))
            for (auto& k : items(field(props, "selection")))
                selected_keys.insert(stable(k));
        if (has(props, "select"))
            require(field(props, "select").kind == Kind::verb, "invalid selection builder");
        positions.reserve(data.size());
        for (size_t i = begin; i < begin + data.size(); ++i) {
            auto k = stable(key(i));
            if (selected_keys.contains(k))
                selected_rows.push_back(i);
            require(positions.emplace(std::move(k), i).second, "duplicate table key");
        }
    }
    bool loaded(size_t row) const override {
        return row >= begin && row - begin < data.size();
    }
    std::optional<size_t> position(const V& value) const override {
        auto it = positions.find(stable(value));
        return it == positions.end() ? std::nullopt : std::optional(it->second);
    }
    V key(size_t row) const override {
        require(loaded(row), "unloaded table position");
        return lib::selected(cell(data, row - begin), id);
    }
    Strings cells(size_t row) const override {
        require(row < count, "table position outside range");
        if (!loaded(row)) {
            Strings placeholders(headings.size());
            placeholders[0] = "Loading…";
            return placeholders;
        }
        auto slot = cell(data, row - begin);
        Strings result;
        for (auto& source : sources) {
            auto value =
                source.kind == Kind::verb ? apply(source, slot, site) : lib::selected(slot, string(source));
            require(value.kind != Kind::any, "table column not present");
            result.push_back(plain(value));
        }
        return result;
    }
};
struct Outline final : RowSource {
    V data;
    std::vector<std::pair<size_t, size_t>> order;
    std::vector<int> state;
    std::unordered_map<std::string, size_t> positions;
    std::optional<size_t> position(const V& value) const override {
        auto it = positions.find(stable(value));
        return it == positions.end() ? std::nullopt : std::optional(it->second);
    }
    int expansion(size_t row) const override {
        return state.at(row);
    }
    explicit Outline(const V& props) : data(field(props, "nodes")) {
        vector_data(data);
        auto n = data.size();
        headings = {name(props, "heading", "Name")};
        std::unordered_map<std::string, size_t> by_id;
        std::vector<std::vector<size_t>> children(n);
        std::set<std::string> expanded, chosen;
        for (auto& k : items(field(props, "expanded")))
            expanded.insert(stable(k));
        if (has(props, "selection"))
            for (auto& k : items(field(props, "selection")))
                chosen.insert(stable(k));
        for (size_t i = 0; i < n; ++i) {
            auto entry = cell(data, i);
            require(by_id.emplace(stable(field(entry, "key")), i).second, "duplicate tree key");
            require(!name(entry, "label").empty(), "missing tree label");
        }
        std::vector<size_t> parent(n, n);
        for (auto& edge : items(field(props, "edges"))) {
            auto p = by_id.find(stable(field(edge, "parent"))), c = by_id.find(stable(field(edge, "child")));
            require(p != by_id.end() && c != by_id.end(), "unknown tree node");
            require(parent[c->second] == n, "multiple parents");
            parent[c->second] = p->second;
            children[p->second].push_back(c->second);
        }
        // Traversal includes hidden branches for cycle detection. Only
        // visible positions enter the index exposed to the window.
        struct Visit {
            size_t index, depth;
            bool visible;
        };
        std::vector<Visit> stack;
        for (size_t i = n; i--;)
            if (parent[i] == n)
                stack.push_back({i, 0, true});
        size_t seen = 0;
        while (!stack.empty()) {
            auto [i, depth, visible] = stack.back();
            stack.pop_back();
            ++seen;
            bool open = false;
            if (visible) {
                auto k = stable(field(cell(data, i), "key"));
                open = expanded.contains(k);
                if (chosen.contains(k))
                    selected_rows.push_back(order.size());
                positions.emplace(std::move(k), order.size());
                order.emplace_back(i, depth);
                state.push_back(children[i].empty() ? -1 : int(open));
            }
            for (auto j = children[i].rbegin(); j != children[i].rend(); ++j)
                stack.push_back({*j, depth + 1, open});
        }
        require(seen == n, "tree contains a cycle");
        count = order.size();
    }
    V key(size_t row) const override {
        return field(cell(data, order.at(row).first), "key");
    }
    Strings cells(size_t row) const override {
        auto [i, depth] = order.at(row);
        std::string prefix = state.at(row) == 1 ? "▾ " : state.at(row) == 0 ? "▸ " : "";
        return {std::string(std::min<size_t>(64, depth) * 2, ' ') + prefix + name(cell(data, i), "label")};
    }
};
struct Points final : RowSource {
    std::shared_ptr<Plot> plot;
    explicit Points(std::shared_ptr<Plot> source) : plot(std::move(source)) {
        headings = {plot->x_label, plot->y_label};
        count = plot->samples.size();
    }
    V key(size_t row) const override {
        return natural(row);
    }
    Strings cells(size_t row) const override {
        auto& point = plot->samples.at(row);
        return {point.horizontal, point.visible ? point.vertical : "Missing"};
    }
};
} // namespace
std::shared_ptr<RowSource> rows(const Node& node, Site site) {
    auto& p = node.properties;
    if (node.kind == "grid")
        return std::make_shared<Grid>(p);
    if (node.kind == "table")
        return std::make_shared<Table>(p, site);
    if (node.kind == "tree")
        return std::make_shared<Outline>(p);
    if (node.plot && node.plot->diagram)
        return std::make_shared<Grid>(field(field(p, "sketch"), "grid"));
    return std::make_shared<Points>(node.plot);
}
} // namespace hap::rt::lib::ui
