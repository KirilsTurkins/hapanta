#include "pipeline/compile.hpp"
#ifndef __aarch64__
#include "common/request_checkpoint.hpp"
#include "x64/continuations.hpp"
#endif
#include "machine/local.hpp"

#include <iostream>

namespace {
namespace fs = std::filesystem;
using namespace hap;
void require(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

#ifndef __aarch64__
void checkpoints() {
    using namespace ir;
    Function fn;
    fn.symbol = "$request";
    fn.values = 10;
    fn.code = {{Action::call, 4, "hp_capture", {Arg::value(1), Arg::imm((uint64_t{2} << 32) | 2)}},
               {Action::call, 5, "hp_self"},
               {Action::call, 6, "hp_join", {Arg::value(2), Arg::value(3)}},
               {Action::call, 7, "hp_call_now", {Arg::value(4), {}, Arg::value(6)}},
               {Action::call, 8, "hp_retire", {Arg::value(7), Arg::value(6)}},
               {Action::call, 9, "hp_call", {Arg::value(4), Arg::value(2), Arg::value(8)}},
               {Action::call, 10, "hp_recur", {Arg::value(5), Arg::value(9), Arg::value(3)}},
               {Action::finish, 0, {}, {Arg::value(10)}}};
    auto suffix = x64::after_request(fn, 3);
    require(suffix && suffix->slots().empty() && suffix->inputs.size() == CheckpointMask::header + 8,
            "saved immutable or consumed input");
    const auto* plan = reinterpret_cast<const uint8_t*>(suffix->inputs.data());
    require((plan[0] & 3) == 3 && CheckpointMask::captures(plan[0]) == 2, "wrong checkpoint mask");
    require(suffix->start == 5 && suffix->reply() == 7 && suffix->alias == 8,
            "missing reply or retirement alias");
    require(suffix->destinations == std::vector<Id>{4, 5} && CheckpointMask::ordinal(plan, 0) == 2 &&
                !CheckpointMask::ordinal(plan, 1),
            "bad lexical reload");
    require(fn.code[4].args[1].id() == 6, "changed original cleanup");

    fn.code[4].args[1] = {};
    fn.code[5].args[1] = Arg::value(6);
    fn.code[0].args[1] = Arg::imm((uint64_t{902} << 32) | 901);
    auto live = x64::after_request(fn, 3);
    require(live && live->slots().size() == 1 && live->slots()[0] == 6 &&
                live->destinations == std::vector<Id>{6, 4, 5},
            "dynamic input lost its stack slot");
    live->slots()[0] = 12;
    const auto* remapped = reinterpret_cast<const uint8_t*>(live->inputs.data());
    require(live->reply() == 7 && live->destinations.front() == 6 &&
                CheckpointMask::ordinal(remapped, 0) == 901 && !CheckpointMask::ordinal(remapped, 1),
            "stack assignment changed the resume plan");
}
#endif

void stages(const fs::path& fixtures, const fs::path& installed) {
#ifdef _WIN32
    const machine::LocalMachine machine(installed / "hapanta.local", machine::Ceiling::native);
#else
    const auto machine = machine::LocalMachine::provision(machine::Ceiling::native);
#endif
    pipeline::Input input{fixtures / "double.hap", installed / "standard"};
    pipeline::Options options;
    unsigned observations = 0;
    options.before = [&](const ir::Program& program) {
        ++observations;
        ir::verify(program);
        require(!program.optimized && !program.functions.empty(), "missed the pre-rewrite boundary");
        require(program.debug.points.empty() != options.debug, "wrong debug policy before rewriting");
    };

    auto native = pipeline::compile(input, options, machine);
    require(observations == 1 && native.program.optimized, "whole-program optimization skipped");
    require(!native.object().empty() && native.report.code_bytes, "missing local object");
    require(native.program.debug.points.empty(), "ordinary object contains checkpoints");

    options.debug = true;
    const auto debug = pipeline::prepare(input, options, machine);
    require(observations == 2 && !debug.optimized && !debug.debug.points.empty(), "missing debug points");
    for (const auto& point : debug.debug.points)
        require(point.module == "$file/double", "unexpected standard-library checkpoint");

    options.debug = false;
    options.optimize = false;
    options.entry = pipeline::Entry::tests;
    input.source = fixtures / "filter.hap";
    auto tests = pipeline::prepare(input, options, machine);
    require(observations == 3 && !tests.optimized && tests.tests, "incorrect unoptimized test plan");

    const auto reject_launch_data = [&] {
        for (const auto entry : {pipeline::Entry::tests, pipeline::Entry::kernels}) {
            options.entry = entry;
            try {
                pipeline::prepare(input, options, machine);
            } catch (const std::invalid_argument&) {
                continue;
            }
            throw std::runtime_error("accepted application launch data with an incompatible entry");
        }
        require(observations == 3, "invalid options reached lowering");
    };
    input.grants.emplace("argv", "");
    reject_launch_data();
    input.grants.clear();
    input.resources.emplace("settings", "limit=4");
    reject_launch_data();
}
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) try {
#else
int main(int argc, char** argv) try {
#endif
    require(argc == 3, "expected fixture and installation paths");
#ifndef __aarch64__
    checkpoints();
#endif
    stages(argv[1], argv[2]);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
