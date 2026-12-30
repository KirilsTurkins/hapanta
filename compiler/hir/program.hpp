#pragma once

#include "hir/module.hpp"

#include <set>

namespace hap::hir {
// The admission boundary is intentionally smaller than the compiler
// pipeline. It cannot see a machine, backend, launch settings or grants.
struct Authority {
    virtual ~Authority() = default;
    virtual void authenticate(const Modules& modules) const = 0;
};

struct Unchecked {
    Modules modules;
    Bindings claimed;
};

namespace detail {
class Binder;
}
class Program {
    Modules modules_;
    Bindings bindings_;
    Access access_;
    std::set<std::string> providers_;
    uint32_t sites_{};
    bool published_{};
    Program(Modules modules, Bindings links, Access access, uint32_t sites);
    friend class detail::Binder;
    friend Program admit(Unchecked, const Authority&);

  public:
    Program(Program&&) = default;
    Program& operator=(Program&&) = default;
    const Modules& modules() const {
        return modules_;
    }
    const Bindings& bindings() const {
        return bindings_;
    }
    // Provider calls observed during mandatory checking, including
    // callbacks and unreachable branches. Never supplied by a release.
    const std::set<std::string>& providers() const {
        return providers_;
    }
    uint32_t sites() const {
        return sites_;
    }
    bool entry() const;
    bool published() const {
        return published_;
    }
    const Access& access() const {
        return access_;
    }
};

// Reconstruct lexical resolution and semantic obligations from the
// definitions and compare them to every supplied edge.
Program admit(Unchecked input, const Authority& authority);
} // namespace hap::hir
