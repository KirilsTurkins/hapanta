#pragma once

namespace hap::ir {
struct Kernel;

// A full backend implements all private kernel ABIs. A backend with
// partial coverage checks candidate kernels before replacing the original
// equations. Both retain ordinary calls to the native runtime.
struct KernelSupport {
    bool (*filter)(const Kernel&) = nullptr;
    bool complete() const {
        return !filter;
    }
    bool accepts(const Kernel& kernel) const {
        return complete() || filter(kernel);
    }
};
} // namespace hap::ir
