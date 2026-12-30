#include "transform/optimize.hpp"
#include "common/result_tags.hpp"
#include "common/form_info.hpp"

#include <algorithm>

#include <charconv>
#include <optional>

namespace hap::transform {
namespace {
using namespace ir;
using Block = std::vector<Instruction>;
bool single(const Instruction& op, std::string_view target, const Arg& use,
            const std::vector<unsigned>& uses) {
    return op.action == Action::call && op.target == target && use.kind == Arg::Kind::value &&
           op.result == use.id() && uses.at(op.result) == 1;
}

// Only eliminate adjacent, single-use producers. The composite operation
// carries every original source site and can replay all shape, range or
// type failures before exposing a result.
bool decode(Block& prior, Instruction& call, const std::vector<unsigned>& uses) {
    if (call.target != "hp_decode" || prior.size() < 2)
        return false;
    const auto& base = prior.back();
    const auto& widen = prior[prior.size() - 2];
    if (!single(base, "hp_number", call.args[0], uses) || base.args[2].text != "ℤ")
        return false;
    const bool expanded =
        single(widen, "hp_widen", call.args[1], uses) && widen.args[0].kind == Arg::Kind::null;
    if (!expanded && !single(widen, "hp_sub", call.args[1], uses))
        return false;
    unsigned radix = 0;
    const auto& text = base.args[1].text;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), radix);
    if (error != std::errc{} || end != text.data() + text.size() || radix < 2 || radix > 256)
        return false;
    auto input = expanded ? widen.args[1] : call.args[1];
    Arg offset, adjust = Arg::imm(0);
    size_t count = expanded ? 2 : 1;
    if (prior.size() > count) {
        const auto& sub = prior[prior.size() - count - 1];
        if (single(sub, "hp_sub", input, uses)) {
            input = sub.args[0];
            offset = sub.args[1];
            adjust = sub.args[3];
            ++count;
        }
    }
    call.target = "hp_decode_digits";
    call.args = {input, offset, Arg::imm(radix), call.args[3], expanded ? widen.args[3] : Arg::imm(0),
                 adjust};
    prior.resize(prior.size() - count);
    return true;
}

// A proved ASCII table creates complete characters. The only other
// bytes to validate are a possible suffix after the flattened rows.
// Consume adjacent single-use operations and retain each original site.
bool text_rows(Block& prior, Instruction& call, const std::vector<unsigned>& uses,
               const std::map<std::string, const ByteMap*, std::less<>>& maps) {
    if (call.target != "hp_utf8" || call.args[0].kind != Arg::Kind::null || prior.size() < 2)
        return false;
    auto input = call.args[1];
    size_t index = prior.size();
    const Instruction* join = nullptr;
    if (single(prior.back(), "hp_join", input, uses)) {
        if (index < 3)
            return false;
        join = &prior[--index];
        input = join->args[0];
    }
    const auto& flat = prior[--index];
    const auto& rank = prior[--index];
    if (!single(flat, "hp_ravel", input, uses) || !single(rank, "hp_byte_rank", flat.args[1], uses))
        return false;
    auto map = maps.find(rank.args[2].text);
    if (map == maps.end() || !map->second->ascii_fields())
        return false;
    auto sites = call.args[2].text + '\0' + rank.args[3].text + '\0' + flat.args[3].text + '\0';
    if (join)
        sites += join->args[3].text + '\0';
    sites += call.args[3].text;
    call.target = "hp_ascii_rank";
    call.args = {rank.args[0], rank.args[1],
                 rank.args[2], Arg::str(std::move(sites)),
                 rank.args[4], join ? join->args[1] : Arg::imm(0)};
    prior.resize(index);
    return true;
}
// A probe of a known decoder outcome needs no materialized text. The
// UTF-8 conversion remains responsible for vector and element checks.
bool validation(Block& prior, Instruction& call, const std::vector<unsigned>& uses) {
    if (prior.size() < 3 || call.target != "hp_field" || call.args[2].text != "exists")
        return false;
    auto& decoded = prior[prior.size() - 3];
    auto& key = prior[prior.size() - 2];
    auto& probe = prior.back();
    if (!single(probe, "hp_probe", call.args[0], uses) || !single(key, "hp_text", probe.args[0], uses) ||
        key.args[1].bits || !single(decoded, "hp_utf8", probe.args[1], uses) ||
        decoded.args[0].kind != Arg::Kind::null)
        return false;
    const ResultTags tags{decoded.args[2].text};
    if (key.args[0].text != tags.success && key.args[0].text != tags.failure)
        return false;
    call.target = "hp_utf8_test";
    call.args = {Arg{}, decoded.args[1], Arg::imm(key.args[0].text == tags.success), decoded.args[3]};
    prior.resize(prior.size() - 3);
    return true;
}
// A probe or inspection may be bound once and selected from several
// guarded arms. Materialize only the requested parts, at the producer.
// This keeps path validation ahead of intervening effects and makes every
// projected value dominate all its uses. Escaping records stay intact.
void observations(Function& f, Program& program) {
    struct Demand {
        bool info;
        std::map<unsigned, Id> parts;
    };
    std::map<Id, Demand> demands;
    for (const auto& op : f.code) {
        if (op.target == "hp_form_info" || op.target == "hp_probe")
            demands.emplace(op.result, Demand{op.target == "hp_form_info", {}});
        if (demands.empty())
            continue;
        for (const auto& arg : op.args) {
            if (arg.kind != Arg::Kind::value)
                continue;
            const auto it = demands.find(arg.id());
            if (it == demands.end())
                continue;
            auto& demand = it->second;
            if (op.target != "hp_field" || &arg != &op.args[0]) {
                demands.erase(it);
                continue;
            }
            const auto& field = op.args[2].text;
            if (demand.info) {
                auto p = std::ranges::find(form_fields, field);
                if (p == form_fields.end())
                    demands.erase(it);
                else
                    demand.parts.try_emplace(static_cast<unsigned>(p - form_fields.begin()), op.result);
            } else if (field == "exists" || field == "value")
                demand.parts.try_emplace(field == "value", op.result);
            else
                demands.erase(it);
        }
    }
    std::erase_if(demands, [](const auto& pair) { return pair.second.parts.empty(); });
    if (demands.empty())
        return;
    Block out;
    out.reserve(f.code.size());
    std::vector<Id> alias(f.values + 1);
    for (auto& op : f.code) {
        for (auto& arg : op.args)
            if (arg.kind == Arg::Kind::value && alias[arg.id()])
                arg = Arg::value(alias[arg.id()]);
        if (auto it = demands.find(op.result); it != demands.end()) {
            const auto& demand = it->second;
            for (const auto& [part, result] : demand.parts) {
                auto args = op.args;
                if (demand.info)
                    args[2] = Arg::imm(part);
                const auto* name = demand.info ? "hp_form_part" : part ? "hp_probe_value" : "hp_probe_exists";
                out.push_back({Action::call, result, name, std::move(args)});
            }
            continue;
        }
        if (op.target == "hp_field") {
            if (auto it = demands.find(op.args[0].id()); it != demands.end()) {
                const auto& d = it->second;
                const auto& field = op.args[2].text;
                const auto part =
                    d.info
                        ? static_cast<unsigned>(std::ranges::find(form_fields, field) - form_fields.begin())
                        : static_cast<unsigned>(field == "value");
                alias[op.result] = d.parts.at(part);
                continue;
            }
        }
        out.push_back(std::move(op));
    }
    f.code = std::move(out);
    program.notes.push_back(f.title + "  projected inspection records " + std::to_string(demands.size()));
}
} // namespace

void numeric_buffers(ir::Program& program) {
    std::map<std::string, const ByteMap*, std::less<>> maps;
    for (auto& k : program.byte_maps)
        maps.emplace(k.symbol, &k);
    for (auto& f : program.functions) {
        std::vector<unsigned> uses(f.values + 1);
        for (auto& op : f.code)
            for (auto& a : op.args)
                if (a.kind == Arg::Kind::value)
                    ++uses.at(a.id());
        Block code;
        code.reserve(f.code.size());
        for (auto& op : f.code) {
            if (!code.empty() && op.target == "hp_raise" &&
                single(code.back(), "hp_text", op.args[1], uses) && code.back().args[1].bits == 0) {
                op.target = "hp_raise_text";
                op.args[1] = std::move(code.back().args[0]);
                code.pop_back();
            }
            if (decode(code, op, uses))
                program.notes.push_back(f.title + "  exact radix reduction from packed digits");

            if (text_rows(code, op, uses, maps))
                program.notes.push_back(f.title + "  ASCII rows into final text storage");
            if (validation(code, op, uses))
                program.notes.push_back(f.title + "  validate UTF-8 without allocating a text value");
            code.push_back(std::move(op));
        }
        f.code = std::move(code);
        observations(f, program);
    }
}

void exact_measures(ir::Program& program) {
    // Let the more specific matrix and byte layout rewrites run first.
    for (auto& f : program.functions) {
        std::vector<unsigned> uses(f.values + 1);
        for (auto& op : f.code)
            for (auto& a : op.args)
                if (a.kind == Arg::Kind::value)
                    ++uses.at(a.id());
        Block code;
        code.reserve(f.code.size());
        for (auto& op : f.code) {
            if (!code.empty() && op.action == Action::call) {
                auto& prior = code.back();
                const bool length = op.target == "hp_length";
                if ((length || op.target == "hp_floor" || op.target == "hp_ceil") &&
                    single(prior, length ? "hp_encode" : "hp_div", op.args[1], uses)) {
                    op.target = length                    ? "hp_digit_count"
                                : op.target == "hp_floor" ? "hp_floor_ratio"
                                                          : "hp_ceil_ratio";
                    op.args = {prior.args[0], prior.args[1], prior.args[3], op.args[3]};
                    program.notes.push_back(f.title +
                                            (length ? "  radix length without a digit vector"
                                                    : "  integer quotient without a rational temporary"));
                    code.pop_back();
                }
            }
            code.push_back(std::move(op));
        }
        f.code = std::move(code);
    }
}
} // namespace hap::transform
