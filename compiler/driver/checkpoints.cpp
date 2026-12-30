#include "driver/checkpoints.hpp"
#include "ir/debug.hpp"
#include "common/json_quote.hpp"

#include <algorithm>
#include <fstream>
#include <numeric>
#include <tuple>

namespace hap::driver {
void write_checkpoints(const std::filesystem::path& path, const ir::DebugInfo& debug) {
    // The map follows source order. The site number follows the executable.
    const auto& points = debug.points;
    std::vector<size_t> order(points.size());
    std::iota(order.begin(), order.end(), size_t{});
    std::ranges::sort(order, {}, [&](size_t i) {
        const auto& p = points[i];
        return std::tuple{std::string_view(p.file), p.start.pack(), i};
    });
    std::ofstream out(path, std::ios::binary);
    out << '[';
    for (auto index : order) {
        const auto& p = points[index];
        if (index != order.front())
            out.put(',');
        out << "{\"site\":" << index + 1 << ",\"file\":";
        quote_json(out, p.file);
        out << ",\"line\":" << p.start.line << ",\"column\":" << p.start.column
            << ",\"endLine\":" << p.end.line << ",\"endColumn\":" << p.end.column
            << ",\"declarationLine\":" << p.declaration.line
            << ",\"declarationColumn\":" << p.declaration.column
            << ",\"entry\":" << (p.entry ? "true" : "false") << ",\"name\":";
        quote_json(out, p.name);
        out << ",\"module\":";
        quote_json(out, p.module);
        out.put('}');
    }
    out << ']';
    out.close();
    if (!out)
        throw std::runtime_error("cannot write checkpoint map");
}
} // namespace hap::driver
