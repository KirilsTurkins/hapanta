#pragma once

#include "hir/module.hpp"
#include "ir/kernel_support.hpp"
#include "common/shape.hpp"

#include <map>

namespace hap::hir {
class Program;
}
namespace hap::ir {
struct Program;
}

namespace hap::sem {
// Source identities live only for one check. The consumer owns their
// representation and may return zero for uninteresting declarations.
// Values and shape pointers are borrowed for the duration of a callback.
using SymbolId = uint32_t;
struct Facts {
    std::string_view type;
    const Shape* shape{};
    bool form{};
    bool effect{};
};
struct Observer {
    virtual ~Observer() = default;
    virtual SymbolId declare(std::string_view name, const Span& at, Facts facts, SymbolId previous) = 0;
    virtual void read(SymbolId id, const Span& at) = 0;
};

// Only local compilation can request hardware-dependent rewrites.
// Source checks and symbol observers have separate entry points.
struct Selection {
    bool optimize = true;
    bool debug = false;
    bool hardware_fma = false;
    bool hardware_avx2 = false;
    ir::KernelSupport kernels{};
};
struct Launch {
    const std::map<std::string, std::string>& grants;
    const std::map<std::string, std::string>& resources;
};
ir::Program application(const hir::Program&, Launch, Selection);
ir::Program tests(const hir::Modules&, Selection);
// A library root must be usable as an import. Application roots can
// additionally contain statements which execute on entry.
enum class Root { application, library };
ir::Program validate(const hir::Modules&, Launch, bool optimize, Root);
ir::Program exports(const hir::Modules& units, bool optimize);

void check(const hir::Modules& units, Observer& observer);
bool calls(const E&, std::string_view op);
bool contains(const E&, std::string_view name);
} // namespace hap::sem
