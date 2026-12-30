#include "ir/program.hpp"

namespace hap::ir {
void DebugInfo::emit(Function& fn, Arg locals, Checkpoint site) {
    points.push_back(std::move(site));
    const auto& p = points.back();
    fn.code.push_back({Action::call,
                       ++fn.values,
                       "hp_debug_point",
                       {std::move(locals), Arg::str(p.file), Arg::str(p.name), Arg::imm(p.start.pack()),
                        Arg::imm(p.end.pack()), Arg::imm(points.size())}});
}

bool DebugInfo::matches(const Function& fn, const Instruction& op, size_t index,
                        const Checkpoint* first) const {
    using Kind = Arg::Kind;
    if (index >= points.size() || op.action != Action::call)
        return false;
    const auto& p = points[index];
    const auto& a = op.args;
    const bool owned = p.declaration.line != 0;
    if (p.module.empty() || p.module.find('\0') != p.module.npos || owned != (p.declaration.column != 0) ||
        p.entry != (owned && !first) || p.declaration.pack() > p.start.pack())
        return false;
    // The top-level initializer spans source files. A named body always
    // has exactly one source file, module and declaration location.
    if (first && (p.declaration.pack() != first->declaration.pack() ||
                  (owned && (p.module != first->module || p.file != first->file))))
        return false;
    return !p.file.empty() && p.file.find('\0') == p.file.npos && !p.name.empty() &&
           p.name.find('\0') == p.name.npos && p.name == fn.title && p.function == fn.symbol &&
           p.start.line && p.start.column && p.end.line && p.end.column && p.start.pack() < p.end.pack() &&
           (a[0].kind == Kind::value || a[0].kind == Kind::null) && a[1].kind == Kind::string &&
           a[1].text == p.file && a[2].kind == Kind::string && a[2].text == p.name &&
           a[3].kind == Kind::immediate && a[3].bits == p.start.pack() && a[4].kind == Kind::immediate &&
           a[4].bits == p.end.pack() && a[5].kind == Kind::immediate && a[5].bits == index + 1;
}
} // namespace hap::ir
