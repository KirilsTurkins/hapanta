#include "driver/build.hpp"
#include "driver/process.hpp"
#include "common/launch.hpp"
#include "syntax/source.hpp"

#include <fstream>
#include <string_view>

namespace hap::driver {
namespace {
using Limit = machine::Ceiling;
// These fields are command-line text. Keep backslashes intact, including
// those in Windows paths used to configure launch capabilities.
std::string argument(std::wstring_view value) {
    const auto raw = std::filesystem::path(value).u8string();
    return {reinterpret_cast<const char*>(raw.data()), raw.size()};
}
void resource(pipeline::Input& input, std::wstring_view option) {
    const auto eq = option.find(L'=');
    if (!eq || eq == option.npos || eq + 1 == option.size())
        throw std::invalid_argument("expected --resource NAME=FILE");
    const auto name = argument(option.substr(0, eq));
    if (name.find('.') != name.npos)
        throw std::invalid_argument("invalid resource field name: " + name);
    const std::filesystem::path path(option.substr(eq + 1));
    if (!std::filesystem::is_regular_file(path))
        throw std::invalid_argument("expected a resource file: " + utf8(path));
    if (input.resources.contains(name))
        throw std::invalid_argument("duplicate resource name: " + name);
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = in.tellg();
    if (size < 0)
        throw std::runtime_error("cannot open resource: " + utf8(path));
    std::string bytes(static_cast<size_t>(size), '\0');
    if (!in.seekg(0).read(bytes.data(), size) || in.peek() != std::char_traits<char>::eof() || in.bad())
        throw std::runtime_error("cannot read resource: " + utf8(path));
    input.resources.emplace(name, std::move(bytes));
}
void grant(pipeline::Input& input, const wchar_t* option) {
    const auto arg = argument(option);
    const auto pos = arg.find('=');
    auto role = arg.substr(0, pos);
    if (!launch::known(role))
        throw std::invalid_argument("unknown launch slot " + role);
    if (!input.grants.emplace(role, pos == arg.npos ? "" : arg.substr(pos + 1)).second)
        throw std::invalid_argument("duplicate launch slot " + role);
}
std::optional<Limit> ceiling(std::wstring_view option) {
    if (option == L"--scalar")
        return Limit::scalar;
#ifndef __aarch64__
    if (option == L"--sse2")
        return Limit::sse2;
    if (option == L"--max256")
        return Limit::avx2;
#endif
    return {};
}
} // namespace

std::optional<BuildCommand> parse_build(int argc, wchar_t** argv) {
    if (argc < 3)
        return {};
    const std::wstring_view name(argv[1]);
    const bool kernels = name == L"kernels", check = name == L"check", explain = name == L"explain";
    const bool run = name == L"test" || name == L"run";
    if (!kernels && !check && !explain && !run && name != L"build")
        return {};

    BuildCommand command;
    command.action = check ? Action::check : explain ? Action::explain : Action::emit;
    command.input.source = argv[2];
    command.verbose = explain || kernels;
    auto& products = command.products;
    auto& options = command.options;
    if (name == L"test")
        options.entry = pipeline::Entry::tests;
    if (kernels)
        options.entry = pipeline::Entry::kernels;
    std::filesystem::path output;
    bool deployment = false;
    for (int i = 3; i < argc; ++i) {
        const std::wstring_view option(argv[i]);
        if (option == L"-o" && i + 1 < argc && output.empty())
            output = argv[++i];
        else if (option == L"--deployment" && name == L"build" && !deployment && i + 1 < argc) {
            const std::wstring_view mode(argv[++i]);
            if (mode != L"desktop" && mode != L"managed")
                throw std::invalid_argument("expected --deployment desktop or managed");
            deployment = true;
            options.managed = mode == L"managed";
        } else if (option == L"--object" && i + 1 < argc && !kernels && products.object.empty())
            products.object = argv[++i];
        else if (option == L"--profile" && name == L"test" && i + 1 < argc && !products.integration) {
            if (std::wstring_view(argv[++i]) != L"integration")
                throw std::invalid_argument("expected --profile integration");
            products.integration = true;
        } else if ((option == L"--gpu-trace" || option == L"--gpu-probe") && (run || name == L"build")) {
            if (options.device_mode != device::Mode::automatic)
                throw std::invalid_argument("choose one GPU diagnostic");
            options.device_mode = option == L"--gpu-trace" ? device::Mode::trace : device::Mode::probe;
        } else if (option == L"--timings" && run)
            products.timings = true;
        else if (option == L"--grant" && i + 1 < argc && !kernels)
            grant(command.input, argv[++i]);
        else if (option == L"--resource" && i + 1 < argc && !kernels &&
                 options.entry != pipeline::Entry::tests)
            resource(command.input, argv[++i]);
        else if (auto limit = ceiling(option)) {
            if (command.ceiling != Limit::native && command.ceiling != *limit)
                return {};
            command.ceiling = *limit;
        } else if (option == L"--no-opt")
            options.optimize = false;
        else if (option == L"--debug" && (name == L"build" || name == L"run"))
            options.debug = true;
        else if (option == L"--debug-map" && i + 1 < argc && name == L"build" && products.debug_map.empty()) {
            products.debug_map = argv[++i];
            if (products.debug_map.empty())
                return {};
        } else if (option == L"--allow-unsigned" && command.input.source.extension() == L".hir")
            command.allow_unsigned = true;
        else if (option == L"--verbose")
            command.verbose = true;
        else if (option == L"--ir-before" && explain)
            command.before = true;
        else if (option == L"--ir" && (explain || kernels))
            command.dump = true;
        else if (option == L"--keep-temporaries" && !kernels && !check)
            options.release_arrays = false;
        else if (option == L"--tests" && (explain || name == L"build"))
            options.entry = pipeline::Entry::tests;
        else if (option == L"--force")
            products.force = true;
        else if (option == L"--" && run) {
            while (++i < argc)
                products.arguments.emplace_back(argv[i]);
        } else
            return {};
    }
#ifndef _WIN32
    if (deployment)
        throw std::invalid_argument("launcher deployment is not yet available on this host");
#endif
    if (deployment && (options.entry != pipeline::Entry::application || options.debug))
        throw std::invalid_argument("--deployment requires an application build without --debug");
    if (products.integration) {
        // Only this explicit profile selects the test module's Main. Ordinary
        // assertion tests still have no launch record or host capabilities.
        if (!output.empty() || !products.object.empty() || command.input.grants.contains("files"))
            throw std::invalid_argument("integration tests own the scratch directory and temporary image");
        options.entry = pipeline::Entry::application;
        auto& grants = command.input.grants;
        grants.emplace("files", "rw:.");
        grants.emplace("argv", "");
        grants.emplace("stdout", "");
        grants.emplace("sink", "stderr");
        grants.emplace("timer", "");
        auto compiler = tools() / "hapanta";
        compiler += executable_suffix;
        grants.emplace("spawn", utf8(compiler));
    }
    if ((kernels && output.empty()) ||
        ((check || explain) && (!output.empty() || !products.object.empty())) ||
        (!options.debug && !products.debug_map.empty()) ||
        (options.entry == pipeline::Entry::tests &&
         (!command.input.grants.empty() || !command.input.resources.empty())))
        return {};
    if (kernels) {
        products.link = false;
        products.object = output;
    } else if (command.action == Action::emit) {
        products.run = run;
        products.window = command.input.grants.contains("window");
        products.executable = !run && output.empty()
                                  ? command.input.source.filename().replace_extension(executable_suffix)
                                  : output;
    }
    return command;
}
} // namespace hap::driver
