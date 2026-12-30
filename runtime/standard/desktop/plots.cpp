#include "standard/desktop/views.hpp"
#include "core/fixed.hpp"

#include "common/decimal.hpp"
#include <cmath>

namespace hap::rt::lib::ui {
namespace {
double number(const V& arg) {
    require(comparable(arg), "chart samples must be finite");
    if (arg.kind == Kind::f64)
        return arg.get<Doubles>()[0];
    if (arg.kind == Kind::f32)
        return arg.get<Singles>()[0];
    if (fixed(arg.kind))
        return with_fixed(arg.kind,
                          [&]<class T> { return static_cast<double>(arg.get<std::vector<T>>()[0]); });
    require(exact(arg.kind), "expected a numeric sample");
    auto real = [](const Integer& i) {
        auto s = i.str();
        double v{};
        require(parse_decimal(s, v), "plot scale outside range");
        return v;
    };
    auto& q = arg.get<Numbers>()[0];
    return real(q.n) / real(q.d);
}
} // namespace
std::shared_ptr<Plot> plot(const V& spec) {
    auto content = unbox(field(spec, "series"));
    auto result = std::make_shared<Plot>();
    auto& out = *result;
    out.kind = string(field(content, "kind"));
    out.label = string(field(spec, "title"));
    out.summary = string(field(spec, "summary"));
    require(!out.label.empty() && !out.summary.empty(), "a chart needs a title and summary");
    if (has(spec, "sketch")) {
        auto sketch = field(spec, "sketch");
        out.diagram = true;
        out.x_label = name(sketch, "xLabel");
        out.y_label = name(sketch, "yLabel");
        auto marks = field(sketch, "marks");
        require(marks.kind == Kind::integer && !marks.form && marks.shape.size() == 2 &&
                    marks.shape[1].length == 6 && marks.shape[0].length <= 20000,
                "invalid plot marks");
        if (has(sketch, "inks")) {
            out.inks = string_vector(field(sketch, "inks"));
            require(out.inks.size() == marks.shape[0].length, "plot colours must match the marks");
            for (auto& ink : out.inks)
                check_color(ink);
        }
        auto read = [&](size_t i, int max) {
            auto value = count(cell(marks, i));
            require(value <= static_cast<size_t>(max), "plot mark outside its bounds");
            return static_cast<int>(value);
        };
        for (size_t i = 0; i < marks.size(); i += 6)
            out.marks.push_back({read(i, 2), read(i + 1, 1000), read(i + 2, 1000), read(i + 3, 1000),
                                 read(i + 4, 1000), read(i + 5, 100)});
        return result;
    }
    auto data = field(content, "series");
    out.x_label = name(data, "xLabel", "x");
    out.y_label = name(data, "yLabel", "y");
    bool bins = out.kind == "histogram";
    require(bins || out.kind == "line" || out.kind == "bars" || out.kind == "scatter", "unknown series type");
    auto x = field(data, bins ? "edges" : "x");
    auto y = bins ? field(content, "counts") : field(data, "y");
    vector_data(x);
    vector_data(y);
    require(x.size() == y.size() + size_t(bins) && y.size() <= 1000000, "chart extent mismatch or budget");
    auto valid = option(data, "valid");
    if (valid.kind != Kind::any)
        require(!valid.form && valid.kind == Kind::flag && valid.shape == y.shape,
                "chart mask shape mismatch");
    if (bins)
        out.summary += " · Underflow " + plain(field(content, "underflow")) + " · Overflow " +
                       plain(field(content, "overflow"));
    bool first = true;
    for (size_t i = 0; i < y.size(); ++i) {
        auto horizontal = cell(x, i), vertical = cell(y, i);
        Point point;
        point.visible = valid.kind == Kind::any || truth(cell(valid, i));
        point.horizontal = plain(horizontal);
        if (bins) {
            point.horizontal =
                "[" + point.horizontal + ", " + plain(cell(x, i + 1)) + (i + 1 == y.size() ? "]" : ")");
            point.x = static_cast<double>(i);
        } else
            point.x = number(horizontal);
        if (point.visible) {
            point.y = number(vertical);
            point.vertical = plain(vertical);
            if (first) {
                out.left = out.right = point.x;
                out.low = out.high = point.y;
                first = false;
            }
            out.left = std::min(out.left, point.x);
            out.right = std::max(out.right, point.x);
            out.low = std::min(out.low, point.y);
            out.high = std::max(out.high, point.y);
        }
        out.samples.push_back(std::move(point));
    }
    if (bins || out.kind == "bars") {
        out.low = std::min(0., out.low);
        out.high = std::max(0., out.high);
    }
    auto domain = [](double& lo, double& hi) {
        if (lo == hi) {
            auto delta = std::max(1., std::abs(lo) * .01);
            lo -= delta;
            hi += delta;
        }
        require(std::isfinite(hi - lo) && hi > lo, "unrepresentable chart domain");
    };
    domain(out.left, out.right);
    domain(out.low, out.high);
    auto viewport = [&](const char* key, double& low, double& high) {
        if (!has(spec, key))
            return;
        auto limits = field(spec, key);
        low = number(field(limits, "low"));
        high = number(field(limits, "high"));
        require(low < high && std::isfinite(high - low), "unrepresentable chart viewport");
    };
    viewport("xAxis", out.left, out.right);
    viewport("yAxis", out.low, out.high);
    if (has(spec, "guides")) {
        auto guides = field(spec, "guides");
        out.edges = strokes(field(guides, "edges"), 1000, y.size(), "chart");
        auto labels = [&](const char* axis) {
            auto words = string_vector(field(guides, axis));
            require(words.size() == 2 && words[0].size() <= 64 && words[1].size() <= 64,
                    "invalid axis labels");
            return words;
        };
        out.horizontal = labels("horizontal");
        out.vertical = labels("vertical");
    }
    return result;
}
} // namespace hap::rt::lib::ui
