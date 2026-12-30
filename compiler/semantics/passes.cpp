#include "semantics/lower.hpp"
#include "hir/program.hpp"

namespace hap::sem {
namespace {
ir::Program lower(const hir::Modules& units, Options options, Root root = Root::application) {
    Compiler c{std::move(options), {}, 0, {}, {}};
    Builder entry(c);
    for (const auto& u : units)
        entry.unit(u, root == Root::application && &u == &units.back(), units);
    entry.complete();
    if (c.options.mode == Mode::test && !c.program.tests)
        throw std::runtime_error("no tests in this source");
    ir::verify(c.program);
    return std::move(c.program);
}
} // namespace

Resolution resolve(const hir::Modules& units, uint32_t sites) {
    Resolution facts;
    facts.access.primary.resize(size_t(sites) + 1);
    facts.access.reads.resize(size_t(sites) + 1);
    Options options;
    options.optimize = false;
    options.recording = &facts;
    auto verified = lower(units, std::move(options));
    for (const auto& function : verified.functions)
        for (const auto& op : function.code)
            if (op.target.starts_with("hp_std_"))
                facts.providers.insert(op.target);
    return facts;
}

void check(const hir::Modules& units, Observer& observer) {
    Options options;
    options.mode = Mode::check;
    options.optimize = false;
    options.observer = &observer;
    (void)lower(units, std::move(options));
}

ir::Program validate(const hir::Modules& units, Launch launch, bool optimize, Root root) {
    Options options;
    options.mode = Mode::check;
    options.optimize = optimize;
    options.launch(launch);
    return lower(units, std::move(options), root);
}
ir::Program application(const hir::Program& graph, Launch launch, Selection selection) {
    if (selection.debug && graph.published())
        throw std::invalid_argument("source checkpoints require a developer build");
    Options options{selection};
    options.bound = &graph.access();
    options.launch(launch);
    return lower(graph.modules(), std::move(options));
}
ir::Program tests(const hir::Modules& units, Selection selection) {
    Options options{selection};
    options.mode = Mode::test;
    return lower(units, std::move(options));
}
} // namespace hap::sem
