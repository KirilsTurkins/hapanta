#include "driver/link.hpp"
#include "driver/checkpoints.hpp"
#include "driver/process.hpp"
#include "artifact/bytes.hpp"
#include "artifact/publish_posix.hpp"
#include "machine/local.hpp"
#include "release/file.hpp"
#include "workspace/catalog.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <iostream>
#include <iterator>
#include <optional>
#include <string_view>
#include <system_error>
#include <stdlib.h>
#include <unistd.h>

namespace hap::driver {
namespace fs = std::filesystem;
namespace {
void require_providers(const obj::Image& image) {
    // Inspect only the references left after dead code removal. In particular
    // a source check or a pack can target another host with different grants.
    for (const auto& symbol : image.symbols) {
        if (!symbol.external || symbol.number)
            continue;
        const std::string_view name = symbol.name;
        const bool grant = name.starts_with("hp_grant_");
        if (!grant && !name.starts_with("hp_std_") && !name.starts_with("hp_pair_"))
            continue;
        if (workspace::available_provider(name))
            continue;
        const auto missing = grant ? "grant '" + symbol.name.substr(9) + "'" : symbol.name;
        throw std::invalid_argument(std::string(target_name) + " has no runtime provider for " + missing);
    }
}

class Stage {
    fs::path directory;

  public:
    fs::path object, image, scratch;
    explicit Stage(const fs::path& target) {
        const auto parent = target.empty() ? fs::temp_directory_path() : fs::absolute(target).parent_path();
        auto pattern = fs::absolute(parent / ".hapanta-XXXXXX").string();
        if (!mkdtemp(pattern.data()))
            throw std::system_error(errno, std::generic_category(), "create private build directory");
        directory = std::move(pattern);
        object = directory / "program.o";
        image = directory / "program";
    }
    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;
    ~Stage() {
        std::error_code ignored;
        if (!scratch.empty())
            fs::remove_all(scratch, ignored);
        fs::remove(object, ignored);
        fs::remove(image, ignored);
        fs::remove(directory, ignored);
    }
    void publish(const fs::path& target, bool force) const {
        if (artifact::commit_file(image, target, force))
            throw std::system_error(errno, std::generic_category(), "publish executable");
    }
};

void link(const Stage& stage, std::string* transcript) {
    const auto code = link_native(stage.object, stage.image, transcript);
    if (code)
        throw std::runtime_error("native link failed with status " + std::to_string(code));
}
} // namespace

int materialize(const Products& products, const fs::path& source, pipeline::NativeProgram&& binary,
                std::optional<release::Application>&& package, const machine::LocalMachine& machine) {
    // The native object already contains the required provider references.
    // The host linker and the running child no longer need the HIR graph.
    package.reset();
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    const std::array inputs{source, compiler_image()};
    const auto& output = products.executable;
    preflight(products.object, L".o", products.force, inputs);
    preflight(output, nullptr, products.force, inputs);
    if (!output.empty() &&
        (same_file(output, products.object) || output.extension() == ".hap" || output.extension() == ".hir" ||
         output.extension() == ".hlib" || output.extension() == ".o" || output.extension() == ".exe"))
        throw std::invalid_argument("expected a separate native executable output");
    const auto& map = products.debug_map;
    if (!map.empty()) {
        if (same_file(map, source) || same_file(map, products.object) || same_file(map, output) ||
            map.extension() == ".hap" || map.extension() == ".hir" || map.extension() == ".hlib")
            throw std::invalid_argument("checkpoint map conflicts with a source or output file");
        preflight(map, nullptr, products.force, inputs);
    }
    if (products.link)
        require_providers(binary.image);
    auto bytes = binary.object();
    binary.image = {};
    if (!products.link) {
        machine.check_domain();
        artifact::publish(products.object, bytes, products.force);
        return 0;
    }
    Stage stage(output);
    artifact::stage(stage.object, bytes);
    // Ordinarily the staged object is the last consumer. A second
    // publication needs the encoding until the link has succeeded.
    if (products.object.empty())
        bytes = obj::Bytes{};
    link(stage, products.transcript);
    std::optional<Stage> metadata;
    if (!map.empty()) {
        metadata.emplace(map);
        write_checkpoints(metadata->image, binary.program.debug);
    }
    machine.check_domain();
    if (!products.object.empty())
        artifact::publish(products.object, bytes, products.force);
    if (!output.empty())
        stage.publish(output, products.force);
    if (metadata)
        metadata->publish(map, products.force);
    if (!products.run)
        return 0;
    bytes = obj::Bytes{};
    binary = {};
    const auto linked = Clock::now();
    if (products.timings)
        std::cerr << "link " << std::chrono::duration_cast<std::chrono::milliseconds>(linked - start).count()
                  << " ms\n";
    if (!products.transcript)
        std::cout.flush();
    auto arguments = products.arguments;
    auto cwd = products.working_directory;
    if (products.integration) {
        auto path = stage.image.parent_path() / "scratch";
        if (!fs::create_directory(path))
            throw std::runtime_error("cannot create integration scratch directory");
        stage.scratch = path;
        cwd = fs::canonical(path).wstring();
        arguments.insert(arguments.begin(), cwd);
    }
    const auto status = execute(output.empty() ? stage.image : fs::absolute(output), arguments,
                                cwd.empty() ? nullptr : cwd.c_str(), products.transcript);
    if (products.timings)
        std::cerr << "execute "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - linked).count()
                  << " ms\n";
    return status;
}
} // namespace hap::driver
