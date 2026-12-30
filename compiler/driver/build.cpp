#include "driver/build.hpp"
#include "ir/inspection.hpp"
#include "workspace/catalog.hpp"
#include "driver/process.hpp"
#include "release/file.hpp"

#include <chrono>
#include <iostream>

namespace hap::driver {
namespace {
void describe(std::ostream& out, const machine::LocalMachine& machine,
              const pipeline::NativeProgram& result) {
    machine.describe(out);
    const auto& report = result.report;
    const auto& p = result.program;
#ifdef __aarch64__
    out << target_name << "  generated NEON kernels=" << report.neon_kernels << '\n';
#else
    out << target_name << "  required SIMD features  AVX=" << report.avx << " AVX2=" << report.avx2
        << " AVX512F=" << report.avx512f << " AVX512VL=" << report.avx512vl << " FMA=" << report.fma
        << " POPCNT=" << report.popcnt << '\n';
#endif
    for (const auto& note : p.notes)
        out << note << '\n';
    for (const auto& detail : report.details)
        out << detail << '\n';
    out << p.functions.size() << " functions, " << p.tests << " tests, "
        << p.kernels.size() + p.byte_maps.size() + p.recurrences.size() + p.specializations.size() +
               p.devices.size()
        << " kernels, " << report.code_bytes << " code bytes, " << result.object().size()
        << " object bytes\n";
}
} // namespace

int build(BuildCommand command, std::ostream& out) {
    const auto installation = tools();
    auto& input = command.input;
    input.standard = installation / "standard";
    std::optional<release::Application> packaged;
    if (input.source.extension() == ".hir") {
        if (command.options.entry != pipeline::Entry::application || command.options.debug ||
            command.products.integration || !input.resources.empty())
            throw std::invalid_argument(
                "releases cannot override resources, add tests, debug or export kernels");
        auto trust = command.allow_unsigned ? release::Trust::development : release::Trust::publisher;
        packaged.emplace(release::open(artifact::read(input.source), trust));
        if (command.action != Action::check || !input.grants.empty())
            packaged->approve(input.grants);
        if (command.action == Action::check) {
            out << "Verified " << packaged->manifest.id << " " << artifact::hex(packaged->identity) << '\n';
            return 0;
        }
    } else if (command.action == Action::check) {
        auto& source = input.source;
        if (!std::filesystem::exists(source) && !source.has_parent_path() && utf8(source).starts_with("std."))
            source = workspace::standard_module(input.standard, utf8(source));
        pipeline::check(input, command.options.optimize);
        out << "Checked " << utf8(source) << '\n';
        return 0;
    }

    // A standalone HIR installation has no pre-existing toolchain
    // receipt. Provision in memory just as the launcher's local compiler does.
#ifndef _WIN32
    const auto machine = machine::LocalMachine::provision(command.ceiling);
#else
    const auto machine = [&] {
        if (packaged)
            return machine::LocalMachine::provision(command.ceiling);
        return machine::LocalMachine(installation / "hapanta.local", command.ceiling);
    }();
#endif
    if (command.before)
        command.options.before = [&out](const ir::Program& program) { ir::inspect(out, program); };
    const auto start = std::chrono::steady_clock::now();
    auto result = packaged ? pipeline::compile(packaged->graph, {input.grants, packaged->manifest.resources},
                                               command.options, machine)
                           : pipeline::compile(input, command.options, machine);
    if (command.products.timings)
        std::cerr << "compile "
                  << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() -
                                                                           start)
                         .count()
                  << " ms\n";
    if (command.verbose)
        describe(out, machine, result);
    if (command.dump)
        ir::print(out, result.program);
    if (command.action == Action::explain)
        return 0;
    // The object owns its symbols, code and resource bytes. Of the IR,
    // only source checkpoints can still be needed during publication.
    input.resources.clear();
    auto checkpoints = std::move(result.program.debug);
    result.program = {};
    result.program.debug = std::move(checkpoints);
    return materialize(command.products, input.source, std::move(result), std::move(packaged), machine);
}
} // namespace hap::driver
