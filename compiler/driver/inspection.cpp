#include "driver/inspection.hpp"
#include "analysis/document.hpp"
#include "artifact/json.hpp"
#include "common/source_snapshot.hpp"
#include "driver/process.hpp"
#include "workspace/project.hpp"

#include <fstream>
#include <iostream>

namespace hap::driver {
namespace {
namespace fs = std::filesystem;
struct Request {
    std::vector<fs::path> roots;
    workspace::Overlays overlays;
};
Request read_request(const fs::path& input) {
    std::ifstream in(input, std::ios::binary);
    if (!in)
        throw std::runtime_error("cannot open source snapshot");
    inspection::Reader reader(in);
    Request request;
    for (auto n = reader.roots(); n; --n)
        request.roots.push_back(path_from_utf8(reader.path()));
    while (auto overlay = reader.document()) {
        auto path = workspace::source_path(path_from_utf8(overlay->path));
        if (!request.overlays.emplace(std::move(path), std::move(overlay->text)).second)
            throw std::invalid_argument("duplicate source overlay");
    }
    return request;
}
int inspect(Request request, bool batch) {
    workspace::Snapshot sources(std::move(request.overlays));
    const auto standard = tools() / "standard";
    if (batch) {
        // A missing root is a request failure. Cache the inputs before
        // emitting the first report so a client never sees a partial array.
        workspace::Query inputs(sources);
        for (const auto& file : request.roots)
            inputs.source(file);
        std::cout.put('[');
    }
    bool first = true;
    for (const auto& file : request.roots) {
        if (!first)
            std::cout.put(',');
        first = false;
        write_analysis(std::cout, analysis::inspect(file, standard, sources));
    }
    if (batch)
        std::cout.put(']');
    if (!std::cout)
        throw std::runtime_error("cannot write source analysis");
    return 0;
}
} // namespace

int inspect_source(const fs::path& file) {
    return inspect(Request{{file}, {}}, false);
}
int inspect_resources(const fs::path& directory) {
    const auto project = workspace::project(directory, false);
    std::cout.put('{');
    json::Fields fields(std::cout);
    for (const auto& [name, path] : project.resources)
        fields.text(name, utf8(path.lexically_relative(directory)));
    std::cout << "}\n";
    return std::cout ? 0 : 1;
}
int inspect_batch(const fs::path& snapshot) {
    return inspect(read_request(snapshot), true);
}
} // namespace hap::driver
