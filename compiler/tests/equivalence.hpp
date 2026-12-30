#pragma once

#include "ir/specialization.hpp"
#include "pipeline/local.hpp"
#include "release/project.hpp"

#include <set>
#include <tuple>

namespace hap::test {
// A comparison of raw opcodes misses wrong helper calls, captures, global
// constants or fault order. Use the private source map and the two verified
// slot tables to account only for data deliberately changed by publication.
class Equivalence {
    std::map<std::string, std::string> locations;
    std::set<std::pair<std::string, std::string>> renamed;

    // A named extent is a relation between dimensions, not necessarily
    // a local variable. Collect the original and released spelling by site.
    static std::vector<std::string_view> names(const hir::Program& program) {
        std::vector<std::string_view> result(size_t(program.sites()) + 1);
        auto term = [&](auto& visit, const E& expr) -> void {
            if (!expr)
                return;
            if (expr->kind == Syntax::name)
                result.at(expr->at.site.value) = expr->text;
            for (const auto& child : expr->args)
                visit(visit, child);
        };
        auto block = [&](auto& visit, const Block& body) -> void {
            for (const auto& stmt : body) {
                term(term, stmt.left);
                term(term, stmt.right);
                term(term, stmt.value);
                visit(visit, stmt.body);
            }
        };
        for (const auto& module : program.modules())
            block(block, module.body);
        return result;
    }
    static void same(bool matching, const char* detail) {
        if (!matching)
            throw std::runtime_error(std::string("release changed ") + detail);
    }
    // Some transformations move a fault site to another argument or
    // assemble a NUL-delimited list. Compare every site in order.
    bool mapped(std::string_view from, std::string_view to) const {
        while (true) {
            const auto source_end = from.find('\0'), release_end = to.find('\0');
            const auto a = from.substr(0, source_end), b = to.substr(0, release_end);
            if (a != b) {
                // Some packed operations prepend a mask or seed to
                // the first fault position. Those bytes must match too.
                const auto pos = b.find("site-");
                if (pos == b.npos || !a.starts_with(b.substr(0, pos)))
                    return false;
                const auto it = locations.find(std::string(b.substr(pos)));
                auto previous = a.substr(pos);
                if (it == locations.end() ||
                    !(previous == it->second || previous.starts_with(it->second + "  ")))
                    return false;
            }
            if (source_end == from.npos || release_end == to.npos)
                return source_end == release_end;
            from.remove_prefix(source_end + 1);
            to.remove_prefix(release_end + 1);
        }
    }

    bool operand(const ir::Instruction& op, size_t index, const ir::Arg& b) const {
        const auto& a = op.args[index];
        if (a.kind != b.kind || a.bits != b.bits)
            return false;
        if (a.text == b.text)
            return true;
        if (a.kind != ir::Arg::Kind::string)
            return false;
        if (mapped(a.text, b.text))
            return true;
        // Captured bindings have names in both the record and indexed
        // layouts. Their numeric slots must still be identical.
        if (index == 2 && (op.target == "hp_field" || op.target == "hp_capture" || op.target == "hp_with" ||
                           op.target == "hp_slot"))
            return renamed.contains({a.text, b.text});
        if (index == 2 && op.target == "hp_dimension") {
            auto pos = a.text.find(':');
            return pos != a.text.npos && b.text.starts_with(a.text.substr(0, pos + 1)) &&
                   renamed.contains({a.text.substr(pos + 1), b.text.substr(pos + 1)});
        }
        return false;
    }

  public:
    Equivalence(const hir::Program& source, const hir::Program& decoded, const release::SourceMap& map) {
        same(source.bindings() == decoded.bindings() && source.providers() == decoded.providers(),
             "bindings or provider identities");
        const auto& from = source.access().keys;
        const auto& to = decoded.access().keys;
        same(from.size() == to.size(), "binding inventory");
        for (size_t i = 0; i < from.size(); ++i) {
            renamed.emplace(from[i].local, to[i].local);
            renamed.emplace(from[i].qualified, to[i].qualified);
        }
        const auto old_names = names(source), new_names = names(decoded);
        for (const auto& link : source.bindings().links)
            if (link.edge == hir::Edge::extent)
                renamed.emplace(old_names.at(link.at.value), new_names.at(link.at.value));
        for (const auto& loc : map) {
            Span site;
            site.site = loc.where.site;
            locations.emplace(site.location(), loc.where.location());
        }
    }

    void program(const ir::Program& original, const ir::Program& published) const {
        same(original.functions.size() == published.functions.size() &&
                 original.kernels.size() == published.kernels.size() &&
                 original.byte_maps.size() == published.byte_maps.size() &&
                 original.devices.size() == published.devices.size() &&
                 original.recurrences.size() == published.recurrences.size() &&
                 original.specializations.size() == published.specializations.size() &&
                 original.literal_arrays == published.literal_arrays &&
                 original.optimized == published.optimized && original.tests == published.tests,
             "specialization inventory");
        for (size_t i = 0; i < original.functions.size(); ++i) {
            const auto& a = original.functions[i];
            const auto& b = published.functions[i];
            same(a.symbol == b.symbol && a.request == b.request && a.specialized == b.specialized &&
                     a.code.size() == b.code.size() && a.parameters == b.parameters && a.values == b.values &&
                     a.visible == b.visible,
                 "function, effect or fallback");
            for (size_t j = 0; j < a.code.size(); ++j) {
                const auto& x = a.code[j];
                const auto& y = b.code[j];
                same(x.action == y.action && x.target == y.target && x.result == y.result,
                     "instruction order");
                for (size_t k = 0; k < x.args.size(); ++k)
                    if (!operand(x, k, y.args[k]))
                        throw std::runtime_error("changed operand " + std::to_string(k) + " of " + x.target +
                                                 " at " + a.symbol + "/" + std::to_string(j));
            }
        }
        for (size_t i = 0; i < original.kernels.size(); ++i) {
            auto fields = [](const ir::Kernel& k) {
                return std::tie(k.symbol, k.algorithm, k.type, k.predicate, k.second, k.combine, k.monad,
                                k.broadcast, k.third, k.width, k.nodes, k.result, k.encoding, k.replay_first,
                                k.visible, k.eliminated, k.simplified);
            };
            const auto& a = original.kernels[i];
            const auto& b = published.kernels[i];
            same(fields(a) == fields(b) && a.sites.size() == b.sites.size(), "kernel terms or guards");
            for (size_t j = 0; j < a.sites.size(); ++j)
                same(mapped(a.sites[j], b.sites[j]), "ordered kernel fault sites");
        }
        for (size_t i = 0; i < original.devices.size(); ++i) {
            const auto& a = original.devices[i];
            const auto& b = published.devices[i];
            same(a.symbol == b.symbol && a.variants == b.variants, "GPU operations, operands or lane types");
        }
        for (size_t i = 0; i < original.byte_maps.size(); ++i) {
            auto fields = [](const ir::ByteMap& m) {
                return std::tie(m.symbol, m.input_bytes, m.widths, m.table, m.visible, m.mode, m.digit_bits);
            };
            same(fields(original.byte_maps[i]) == fields(published.byte_maps[i]), "byte map or table");
        }
        for (size_t i = 0; i < original.recurrences.size(); ++i) {
            const auto& a = original.recurrences[i];
            const auto& b = published.recurrences[i];
            same(a.symbol == b.symbol && a.visible == b.visible && a.layout() == b.layout() &&
                     a.code == b.code,
                 "recurrence state or transitions");
        }
        for (size_t i = 0; i < original.specializations.size(); ++i) {
            const auto& a = *original.specializations[i];
            const auto& b = *published.specializations[i];
            same(a.symbol == b.symbol && a.kernel.index() == b.kernel.index() &&
                     std::string_view(a.entry()) == b.entry() && a.layout() == b.layout() &&
                     a.dyad() == b.dyad() && mapped(a.metadata(), b.metadata()),
                 "specialization entry, layout or metadata");
        }
    }

    // Re-emit the source program with only the substitutions explicitly
    // approved above. Compare all object bytes including constants, their
    // references and symbol metadata. The independent comparison below
    // still checks the two unmodified machine-code images.
    void stored_data(ir::Program source, const pipeline::NativeProgram& published,
                     const machine::LocalMachine& machine) const {
        const auto& release = published.program;
        program(source, release);
        for (size_t i = 0; i < source.functions.size(); ++i) {
            auto& code = source.functions[i].code;
            for (size_t j = 0; j < code.size(); ++j) {
                auto& args = code[j].args;
                for (size_t k = 0; k < args.size(); ++k)
                    if (args[k].kind == ir::Arg::Kind::string)
                        args[k].text = release.functions[i].code[j].args[k].text;
            }
        }
        for (size_t i = 0; i < source.kernels.size(); ++i)
            source.kernels[i].sites = release.kernels[i].sites;
        machine::Report report;
        same(pipeline::object_bytes(machine::emit(source, machine, report)) == published.object(),
             "stored constants, references or object metadata");
    }

    void objects(const pipeline::NativeProgram& original, const pipeline::NativeProgram& published) const {
        auto requirements = [](const machine::Report& r) {
            return std::tie(r.code_bytes, r.avx, r.avx2, r.avx512f, r.avx512vl, r.fma, r.popcnt,
                            r.neon_kernels);
        };
        same(requirements(original.report) == requirements(published.report), "instruction requirements");
        for (const auto area : {obj::Area::text, obj::Area::procedures, obj::Area::unwind}) {
            const auto& a = original.image.sections[static_cast<size_t>(area)];
            const auto& b = published.image.sections[static_cast<size_t>(area)];
            if (area != obj::Area::text)
                same(a.bytes == b.bytes, "unwind data");
            same(a.refs.size() == b.refs.size(), "relocation count");
            for (size_t i = 0; i < a.refs.size(); ++i) {
                const auto& x = a.refs[i];
                const auto& y = b.refs[i];
                same(x.kind == y.kind && x.offset == y.offset, "relocation location or type");
                const auto& s = original.image.symbols.at(x.symbol);
                const auto& t = published.image.symbols.at(y.symbol);
                same(s.number == t.number && s.external == t.external && s.function == t.function,
                     "relocation target section or scope");
                // Source locations and private names change offsets in .rdata.
                // All semantic operands above must still agree.
                if (s.number != static_cast<unsigned>(obj::Area::data) + 1)
                    same(s.name == t.name && s.offset == t.offset, "relocation target");
            }
        }
    }
};
} // namespace hap::test
