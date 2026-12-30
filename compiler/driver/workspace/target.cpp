#include "driver/workspace/cache.hpp"

#include "driver/build.hpp"
#include "driver/pack.hpp"
#include "driver/process.hpp"
#include "driver/project.hpp"
#include "pipeline/library.hpp"
#include "release/edition.hpp"
#include "release/project.hpp"
#include "workspace/bind.hpp"
#include "workspace/packages.hpp"

#include <sstream>

namespace hap::driver::workspaces {
namespace {
using namespace artifact;

BuildCommand project_command(const Package& package, const Work& item, const dist::Profile& profile,
                             bool optimize, workspace::BuildSession& session) {
    // Use the ordinary directory command to expand resources, grants and
    // test isolation. No workspace-specific defaults can add capabilities.
    const auto& action = item.step.action;
    std::vector<std::wstring> values{L"hapanta", path_from_utf8(action).wstring(),
                                     package.directory.wstring()};
    if (!optimize)
        values.emplace_back(L"--no-opt");
    if (profile.cpu != "native" && action != "check")
        values.emplace_back(path_from_utf8("--" + profile.cpu).wstring());
    if (profile.base == "debug" && (action == "build" || action == "run"))
        values.emplace_back(L"--debug");
    if (action == "build")
        values.insert(values.end(), {L"-o", item.output.wstring()});
    for (const auto& grant : item.explicit_grants)
        values.insert(values.end(), {L"--grant", path_from_utf8(grant).wstring()});
    if (!item.arguments.empty()) {
        values.emplace_back(L"--");
        for (const auto& arg : item.arguments)
            values.emplace_back(path_from_utf8(arg).wstring());
    }
    std::vector<wchar_t*> argv;
    for (auto& value : values)
        argv.push_back(value.data());
    ProjectCommand member(static_cast<int>(argv.size()), argv.data(), &session.sources);
    auto command = parse_build(static_cast<int>(member.pointers.size()), member.pointers.data());
    if (!command)
        throw std::invalid_argument("invalid workspace target or unsupported CPU profile for " +
                                    package.name);
    command->input.session = &session;
    if (action == "run")
        command->products.working_directory = session.graph.local.file.parent_path().wstring();
    return std::move(*command);
}

Digest resource_digest(const std::map<std::string, std::string>& values) {
    Writer bytes;
    for (const auto& [key, value] : values) {
        bytes.text(key);
        bytes.raw(sha256(view(value)));
    }
    return sha256(bytes.data());
}

void publish_release(const fs::path& file, const fs::path& output, const release::Manifest& manifest,
                     bool replace, workspace::BuildSession& session, std::ostream& log) {
    const auto source = workspace::bind(workspace::resolve(file, tools() / "standard", &session));
    const auto graph = release::project(source, release::edition(), nullptr);
    const auto bytes = release::pack(graph, manifest, {});
    const auto app = release::open(bytes, release::Trust::development);
    publish(output, bytes, replace);
    log << "Packed " << utf8(output) << "  " << manifest.id << ' ' << manifest.version
        << "\nUnsigned development release. Local compilation requires --allow-unsigned.\n"
        << "Release " << hex(app.identity) << '\n';
}

struct Target {
    workspace::BuildSession& session;
    Cache& cache;
    const Options& options;
    Work& item;
    const dist::Step& step = item.step;
    const Package& package = session.graph.local.packages.at(step.package);
    const fs::path root = session.graph.local.file.parent_path();
    const fs::path standard = tools() / "standard";
    const dist::Profile profile = dist::builtin_profile(step.profile)
                                      ? dist::Profile{step.profile}
                                      : session.graph.local.profiles.at(step.profile);
    const bool optimize = options.optimize && profile.base == "release";
    std::ostringstream log;

    void run(BuildCommand& command) {
        // Keep any child diagnostics with the step even when linking throws.
        command.products.transcript = &item.log;
        log << package.name << "  " << utf8(command.input.source) << '\n';
        item.code = build(std::move(command), log);
        log << item.log;
        if (item.code)
            item.error = step.action + " exited with status " + std::to_string(item.code);
    }
    void check() {
        if (!package.modules.empty()) {
            pipeline::check_library(session, package, standard, optimize);
            log << "Checked library " << package.name << '\n';
        }
        if (!package.entry.empty()) {
            auto command = project_command(package, item, profile, optimize, session);
            run(command);
        } else if (package.modules.empty()) {
            const auto file = package.directory /
                              ((package.tests.empty() ? std::wstring(L"tests") : package.tests) + L".hap");
            require_local_project_path(file);
            if (package.tests.empty() && !session.sources.exists(file)) {
                log << "No declared build targets in " << package.name << '\n';
                return;
            }
            pipeline::check({file, standard, {}, {}, &session}, optimize);
            log << "Checked tests " << package.name << '\n';
        }
    }

    void produce() {
        const auto prior = previous(root, item, options.force);
        const bool replace = options.force || prior.has_value();
        if (!prior) {
            item.reason = options.force         ? "forced"
                          : item.output.empty() ? "no previous check"
                                                : "missing output";
            if (options.plan)
                return;
        }
        const bool native = step.action == "build" && !item.output.empty(), pack = step.action == "pack";
        Receipt stamp;
        auto& key = stamp.inputs;
        Writer settings;
        for (const auto& word :
             {step.package, step.action, step.profile, step.version, step.id, profile.base, profile.cpu})
            settings.text(word);
        settings.octet(optimize);
        fs::path source;
        std::optional<BuildCommand> command;
        release::Manifest manifest;
        if (native) {
            command = project_command(package, item, profile, optimize, session);
            command->products.force = replace;
            command->products.support = &stamp.support;
            key.resources = resource_digest(command->input.resources);
            for (const auto& [role, grant] : command->input.grants) {
                settings.text(role);
                settings.text(grant);
            }
        } else if (pack) {
            manifest.id = step.id;
            manifest.version = step.version;
            std::vector<fs::path> files;
            size_t remaining = release::max_resources;
            source = project_release(package.directory, true, manifest, files, remaining, &session.sources);
            require_local_project_path(source);
            key.resources = resource_digest(manifest.resources);
            settings.octet(manifest.outbox);
            for (const auto& role : manifest.required)
                settings.text(role);
        }
        key.settings = sha256(settings.data());
        key.compiler = cache.toolchain();
        if (prior) {
            // Probing a previous inventory must not add imports the current
            // source no longer uses to a newly published receipt.
            auto probe = session.target();
            const auto checked = cache.sources(probe, prior->inventory);
            if (checked) {
                key.sources = *checked;
                if (native && prior->inputs.compiler == key.compiler)
                    key.runtime = cache.runtime(prior->support);
                item.reason = change(prior->inputs, key);
            } else
                item.reason = "sources changed";
            if (item.reason.empty()) {
                item.status = "up-to-date";
                item.reason = "inputs and output match";
                return;
            }
        }
        if (options.plan)
            return;

        prepare_output(root, item);
        if (step.action == "build" && !package.modules.empty()) {
            pipeline::check_library(session, package, standard, optimize);
            log << "Checked library " << package.name << '\n';
        }
        if (native) {
            run(*command);
            if (item.code)
                return;
            key.runtime = cache.runtime(stamp.support);
            log << "Built " << utf8(item.output) << '\n';
        } else if (pack) {
            publish_release(source, item.output, manifest, replace, session, log);
        } else if (step.action == "library") {
            auto archive = pipeline::library(session, package, standard, optimize);
            archive.version = step.version;
            const auto bytes = dist::encode(archive);
            publish(item.output, bytes, replace);
            log << "Built " << package.name << ' ' << step.version << "  " << utf8(item.output) << '\n';
        }
        if (!item.output.empty())
            stamp.output = sha256(read(item.output));
        stamp.inventory = observed(session);
        if (const auto actual = cache.sources(session, stamp.inventory))
            key.sources = *actual;
        else
            stamp.inventory.clear();
        record(root, item, stamp);
    }

    void execute() {
        if (!item.receipt.empty())
            produce();
        else {
            item.reason = options.plan && step.action == "run" ? "requires --allow-run" : "always run";
            if (options.plan)
                return;
            if (step.action == "test" || step.action == "run") {
                auto command = project_command(package, item, profile, optimize, session);
                run(command);
            } else
                check();
        }
    }
};
} // namespace

void perform(workspace::BuildSession& session, Cache& cache, const Options& options, Work& item) {
    auto inputs = session.target();
    Target target{inputs, cache, options, item};
    target.execute();
    item.log = target.log.str();
    if (item.status.empty())
        item.status = item.code ? "failed" : options.plan ? "planned" : "done";
}
} // namespace hap::driver::workspaces
