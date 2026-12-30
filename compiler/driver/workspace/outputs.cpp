#include "driver/workspace/cache.hpp"

#include "driver/link.hpp"
#include "driver/project.hpp"

#include <algorithm>

namespace hap::driver::workspaces {
namespace {
using namespace artifact;
constexpr std::string_view magic = "Hapanta build receipt 1";
constexpr std::string_view suffix = ".hap-build";
constexpr std::string_view library_check = ".library.hap-check";
constexpr size_t max_receipt = 4 * 1024 * 1024;

fs::path folder(const fs::path& root, const Package& package, const std::string& profile) {
    auto parent = root / ".hapanta" / (profile == "release" ? "build" : "build-" + profile);
    const auto relative = package.directory.lexically_relative(root);
    if (relative.empty() || *relative.begin() == "..")
        throw std::invalid_argument("workspace output is outside the root");
    return relative == "." ? parent : parent / relative;
}
void directories(const fs::path& root, const fs::path& folder, bool create) {
    auto parent = root;
    const auto relative = folder.lexically_relative(root);
    if (relative.empty() || *relative.begin() != ".hapanta")
        throw std::invalid_argument("unexpected workspace build directory");
    for (const auto& part : relative) {
        parent /= part;
        require_local_project_path(parent);
        if (create) {
            fs::create_directory(parent);
            require_local_project_path(parent);
        }
        if (fs::exists(parent) && !fs::is_directory(parent))
            throw std::invalid_argument("expected a build directory at " + utf8(parent));
    }
}
bool regular(const fs::path& path) {
    require_local_project_path(path);
    const auto type = fs::symlink_status(path).type();
    if (type == fs::file_type::not_found)
        return false;
    if (type != fs::file_type::regular)
        throw std::invalid_argument("expected a regular build output at " + utf8(path));
    return true;
}
Digest identity(const fs::path& root, const fs::path& output) {
    return sha256(view(utf8(output.lexically_relative(root))));
}
std::optional<Receipt> load(const fs::path& root, const fs::path& path) {
    if (!regular(path) || fs::file_size(path) > max_receipt)
        return {};
    const auto data = read(path, max_receipt);
    try {
        Reader in(data);
        if (in.text() != magic || in.digest() != identity(root, path))
            return {};
        Receipt stamp;
        auto& key = stamp.inputs;
        key.settings = in.digest();
        key.sources = in.digest();
        key.resources = in.digest();
        key.compiler = in.digest();
        key.runtime = in.digest();
        stamp.output = in.digest();
        stamp.support = in.text(64);
        for (auto owners = in.count(65536, 8); owners; --owners) {
            auto [entry, fresh] = stamp.inventory.try_emplace(in.text(4096));
            if (!fresh)
                return {};
            for (auto modules = in.count(65536, 4); modules; --modules)
                if (!entry->second.insert(in.text(1024)).second)
                    return {};
        }
        in.finish();
        return stamp;
    } catch (const std::invalid_argument&) {
        return {};
    }
}
} // namespace

void destinations(const fs::path& root, const Package& package, Work& item) {
    const auto& step = item.step;
    const auto parent = folder(root, package, step.profile);
    if (step.action == "build" && !package.entry.empty())
        item.output = parent / (package.entry + executable_suffix);
    else if (step.action == "build" && !package.modules.empty())
        item.receipt = parent / library_check;
    else if (step.action == "library")
        item.output = parent / ("library-" + step.version + ".hlib");
    else if (step.action == "pack")
        item.output = parent / (utf8(fs::path(package.entry)) + "-" + step.version + ".hir");
    if (!item.output.empty()) {
        item.receipt = item.output;
        item.receipt += ".hap-build";
    }
}

void validate_outputs(const fs::path& root, const std::vector<Work>& work, bool force) {
    std::set<fs::path, workspace::PathOrder> files, parents;
    for (const auto& item : work) {
        const auto& output = item.output;
        if (item.receipt.empty())
            continue;
        directories(root, item.receipt.parent_path(), false);
        for (auto path = item.receipt.parent_path(); path != root; path = path.parent_path())
            parents.insert(path);
        for (const auto& path : {output, item.receipt}) {
            if (path.empty())
                continue;
            if (!files.insert(path).second)
                throw std::invalid_argument("conflicting workspace outputs at " + utf8(path));
            regular(path);
        }
        if (!force && fs::exists(item.receipt) && !load(root, item.receipt))
            throw std::invalid_argument("invalid build receipt at " + utf8(item.receipt) +
                                        ". Use --force to replace it");
        if (!force && !output.empty() && fs::exists(output) && !fs::exists(item.receipt))
            throw std::invalid_argument(utf8(output) +
                                        " exists without a build receipt, use --force to replace it");
    }
    for (const auto& file : files)
        if (parents.contains(file))
            throw std::invalid_argument("workspace output conflicts with a directory at " + utf8(file));
}

void prepare_output(const fs::path& root, const Work& item) {
    directories(root, item.receipt.parent_path(), true);
    if (!item.output.empty())
        regular(item.output);
    regular(item.receipt);
}

std::optional<Receipt> previous(const fs::path& root, const Work& item, bool force) {
    directories(root, item.receipt.parent_path(), false);
    const auto& output = item.output;
    const auto exists = !output.empty() && regular(output);
    const auto stamp = load(root, item.receipt);
    if (force)
        return {};
    if (!stamp && regular(item.receipt))
        throw std::invalid_argument("invalid build receipt at " + utf8(item.receipt) +
                                    ". Use --force to replace it");
    if (output.empty())
        return stamp;
    if (!exists)
        return {};
    if (!stamp || fs::file_size(output) > maximum || sha256(read(output)) != stamp->output)
        throw std::invalid_argument(utf8(output) + " exists and was modified, use --force to replace it");
    return stamp;
}

void record(const fs::path& root, const Work& item, const Receipt& stamp) {
    directories(root, item.receipt.parent_path(), false);
    regular(item.receipt);
    Writer bytes;
    bytes.text(magic);
    bytes.raw(identity(root, item.receipt));
    const auto& key = stamp.inputs;
    for (const auto& digest :
         {key.settings, key.sources, key.resources, key.compiler, key.runtime, stamp.output})
        bytes.raw(digest);
    bytes.text(stamp.support);
    bytes.u32(narrow(stamp.inventory.size()));
    for (const auto& [owner, modules] : stamp.inventory) {
        bytes.text(owner);
        bytes.u32(narrow(modules.size()));
        for (const auto& name : modules)
            bytes.text(name);
    }
    if (bytes.data().size() > max_receipt)
        throw std::invalid_argument("workspace build receipt exceeds 4 MiB");
    publish(item.receipt, bytes.data());
}

std::vector<Work> clean(const dist::Workspace& graph, const Options& options) {
    const auto root = graph.file.parent_path();
    const auto& selection = options.selection;
    std::vector<Work> result;
    // Visit only member output directories. A receipt contains no paths to
    // follow. Neither a removed member nor a link can redirect a clean.
    for (const auto& name : dist::select_packages(graph, selection)) {
        const auto parent = folder(root, graph.packages.at(name), selection.profile);
        directories(root, parent, false);
        if (!fs::is_directory(parent))
            continue;
        std::set<fs::path> receipts;
        for (const auto& entry : fs::directory_iterator(parent)) {
            const auto& path = entry.path();
            if (path.filename() == library_check ||
                (path.extension() == suffix && path.stem().has_filename() && path.stem() != "." &&
                 path.stem() != ".."))
                receipts.insert(path);
        }
        for (const auto& path : receipts) {
            const auto stamp = load(root, path);
            if (!stamp)
                continue;
            auto& item = result.emplace_back();
            item.number = result.size();
            item.step.action = "clean";
            item.step.package = name;
            item.step.profile = selection.profile;
            item.receipt = path;
            if (path.filename() != library_check)
                item.output = parent / path.stem();
            const auto exists = !item.output.empty() && regular(item.output);
            if (exists &&
                (fs::file_size(item.output) > maximum || sha256(read(item.output)) != stamp->output)) {
                item.status = "preserved";
                item.reason = "modified output";
            } else {
                item.status = options.plan ? "planned" : "removed";
                item.reason = item.output.empty() ? "library check"
                              : exists            ? "managed output"
                                                  : "orphaned receipt";
            }
        }
    }
    if (!options.plan)
        for (const auto& item : result)
            if (item.status == "removed") {
                previous(root, item, false);
                if (!item.output.empty())
                    fs::remove(item.output);
                fs::remove(item.receipt);
            }
    return result;
}
} // namespace hap::driver::workspaces
