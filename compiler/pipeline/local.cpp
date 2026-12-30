#include "pipeline/passes.hpp"

#include "transform/optimize.hpp"
#include "machine/local.hpp"

namespace hap::pipeline {
sem::Selection detail::setup(const Options& options, const machine::LocalMachine& machine) {
    sem::Selection lowering;
    lowering.debug = options.debug;
    lowering.optimize = options.optimize && !options.debug;
    const auto target = machine.target();
    lowering.hardware_fma = target.fma;
    lowering.hardware_avx2 = !target.scalar && target.avx2;
    return lowering;
}

ir::Program detail::passes(ir::Program program, const Options& options, const sem::Selection& lowering) {
    if (options.before)
        options.before(program);
    if (lowering.optimize) {
        transform::optimize(program, options.release_arrays, lowering.hardware_avx2, lowering.kernels);
        ir::verify(program);
    }
    return program;
}

ir::Program prepare(const hir::Program& graph, Launch launch, const Options& options,
                    const machine::LocalMachine& machine) {
    if (options.entry != Entry::application)
        throw std::invalid_argument("an application graph requires an application entry");
    const auto lowering = detail::setup(options, machine);
    return detail::select(options, lowering, [&](sem::Selection selection) {
        return sem::application(graph, {launch.grants, launch.resources}, selection);
    });
}
NativeProgram compile(const hir::Program& graph, Launch launch, const Options& options,
                      const machine::LocalMachine& machine) {
    NativeProgram result;
    result.program = prepare(graph, launch, options, machine);
    result.image =
        machine::emit(result.program, machine, result.report, options.managed, options.device_mode);
    return result;
}
} // namespace hap::pipeline
