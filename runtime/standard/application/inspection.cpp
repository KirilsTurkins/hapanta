#include "standard/application/tool_port.hpp"
#include "standard/data/exports.hpp"
#include "common/source_snapshot.hpp"
#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#include "standard/system/process.hpp"

#include <fstream>

namespace hap::rt::lib {
namespace fs = std::filesystem;
using tool::path_text;

namespace {
struct AnalysisPort final : tool::Port {};
std::shared_ptr<AnalysisPort> analysis_port(const V& arg) {
    auto port = std::dynamic_pointer_cast<AnalysisPort>(handle<tool::Port>(arg));
    require(bool(port), "source inspection requires an analysis grant");
    return port;
}
} // namespace

HAP_GRANT(analysis) {
    bare(value);
    return resource(std::make_shared<AnalysisPort>());
}

HAP_STD(analysis,Receive) try {
    auto port = analysis_port(a);
    auto session = port->claim();
    return port->input();
} catch (const std::exception& e) {
    return tool::failure(e.what());
}

// std.dev.analysis writes the request. The host only stages it and launches
// the fixed compiler command. Relative paths belong to the calling tool.
HAP_STD(analysis,Batch) try {
    auto port = analysis_port(a);
    const auto& data = string(b);
    require(data.size() <= inspection::max_encoded, "source snapshot exceeds the size limit");
    tool::Scratch work;
    const auto snapshot = work.directory / "snapshot";
    {
        std::ofstream file(snapshot, std::ios::binary);
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
        file.close();
        require(bool(file), "cannot write source snapshot");
    }
    const auto result =
        run_child(port->compiler, {"inspect", "--batch", path_text(snapshot)}, inspection::max_request,
                  std::chrono::seconds(20), fs::current_path());
    if (result.status)
        return tool::failure(result.error);
    return tag("analysis", bytes(result.output));
} catch (const std::exception& e) {
    return tool::failure(e.what());
}
} // namespace hap::rt::lib
