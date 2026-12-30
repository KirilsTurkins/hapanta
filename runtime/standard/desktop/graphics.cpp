#include "standard/web/html.hpp"

#include <algorithm>

namespace hap::rt::lib::html {
// Project through the native plot's scale while the view is alive.
// Retain gaps so the library can break lines and size bars by slot count.
V coordinates(const ui::Plot& plot) {
    Doubles xs, ys;
    Flags visible;
    auto shape = vector_shape(plot.samples.size());
    xs.reserve(plot.samples.size());
    ys.reserve(plot.samples.size());
    visible.reserve(plot.samples.size());
    for (const auto& point : plot.samples) {
        auto shown = plot.inside(point);
        visible.push_back(shown);
        xs.push_back(shown ? plot.x(point.x) : 0.);
        ys.push_back(shown ? plot.y(point.y) : 0.);
    }
    const auto baseline = plot.y(std::clamp(0., plot.low, plot.high));
    return record({{"kind", text(plot.kind)},
                   {"summary", text(plot.summary)},
                   {"xLabel", text(plot.x_label)},
                   {"yLabel", text(plot.y_label)},
                   {"base", stored(Kind::f64, Doubles{baseline})},
                   {"visible", stored(Kind::flag, std::move(visible), shape)},
                   {"x", stored(Kind::f64, std::move(xs), shape)},
                   {"y", stored(Kind::f64, std::move(ys), shape)}});
}
} // namespace hap::rt::lib::html
