#include "pipeline/compile.hpp"

#include "pipeline/passes.hpp"
#include "pipeline/library.hpp"
#include "workspace/bind.hpp"
#include "workspace/packages.hpp"

namespace hap::pipeline {
hir::Program application(const Input& input) {
    return workspace::bind(workspace::resolve(input.source, input.standard, input.session));
}

void check(const Input& input, bool optimize) {
    check_sources(workspace::resolve(input.source, input.standard, input.session), input, optimize,
                  sem::Root::application);
}
void check_sources(std::vector<SourceUnit> sources, const Input& input, bool optimize, sem::Root root) {
    Options options;
    options.optimize = optimize;
    auto verified = sem::validate(workspace::detach(std::move(sources), false),
                                  {input.grants, input.resources}, optimize, root);
    (void)detail::passes(std::move(verified), options, {optimize});
}

ir::Program prepare(const Input& input, const Options& options, const machine::LocalMachine& machine) {
    if (options.entry == Entry::application)
        return prepare(application(input), {input.grants, input.resources}, options, machine);
    if (options.entry == Entry::kernels) {
        if (!input.resources.empty())
            throw std::invalid_argument("kernel exports cannot have application resources");
        if (options.debug || !input.grants.empty())
            throw std::invalid_argument("kernel exports cannot have checkpoints or launch grants");
        return sem::exports(
            workspace::detach(workspace::resolve(input.source, input.standard, input.session), false),
            options.optimize);
    }
    if (!input.grants.empty())
        throw std::invalid_argument("test builds cannot have launch grants");
    if (!input.resources.empty())
        throw std::invalid_argument("test builds cannot have application resources");
    auto lowering = detail::setup(options, machine);
    auto units = workspace::detach(workspace::resolve(input.source, input.standard, input.session), false);
    return detail::select(options, lowering,
                          [&](sem::Selection selection) { return sem::tests(units, selection); });
}

NativeProgram compile(const Input& input, const Options& options, const machine::LocalMachine& machine) {
    // Source builds own the graph only through lowering. Finish prepare
    // before allocating native code, relocations and literal sections.
    NativeProgram result;
    result.program = prepare(input, options, machine);
    const bool managed = options.entry == Entry::application && options.managed;
    result.image = machine::emit(result.program, machine, result.report, managed, options.device_mode);
    return result;
}
} // namespace hap::pipeline
