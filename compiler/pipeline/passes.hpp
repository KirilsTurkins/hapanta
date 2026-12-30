#pragma once

#include "pipeline/local.hpp"
#include "semantics/frontend.hpp"
#ifdef __aarch64__
#include "arm64/generate.hpp"
#endif

namespace hap::pipeline::detail {
// Shared with source-only testing and diagnostic modes. This step does
// not emit code. It always starts from verified lowering output.
ir::Program passes(ir::Program program, const Options& options, const sem::Selection& lowering);
sem::Selection setup(const Options&, const machine::LocalMachine&);
// A target can decline a specialized loop while retaining the ordinary
// native calls for the same verified equation. This choice applies equally
// to source, packaged graphs, and tests. Exports have a fixed caller ABI.
template <class Lower> ir::Program select(const Options& options, sem::Selection selection, Lower lower) {
#ifdef __aarch64__
    selection.kernels.filter = arm64::supports_kernel;
#endif
    auto program = passes(lower(selection), options, selection);
#ifdef __aarch64__
    // A later pass may introduce a new kernel family. Never publish the
    // partially lowered graph. For example, scalar operands still need
    // normalization by the region pass before a dense map can run.
    if (selection.optimize && !arm64::supports(program)) {
        selection.optimize = false;
        program = passes(lower(selection), options, selection);
        program.notes.push_back("ARM64 ordinary calls for unavailable equation specializations");
    }
#endif
    return program;
}
} // namespace hap::pipeline::detail
