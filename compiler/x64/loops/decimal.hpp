#pragma once
#include "x64/loops/facts.hpp"
#include <array>

namespace hap::x64::loops::proof {
// A sequence of adjacent biased bytes, interpreted as a positional
// number. Covered checks may disappear only if a later pack covers
// them within the same straight-line region.
struct Digits {
    Id base = 0, index = 0;
    int32_t displacement = 0;
    unsigned width = 0, bias = 0;
    bool covered = false;
    std::array<Id, 4> pieces{};
    unsigned shift = 0;
    bool binary = false;
};
inline std::vector<Digits> decimals(const ir::LoopPlan& plan, const std::vector<Fact>& facts) {
    auto& code = plan.code;
    std::vector<Digits> result(code.size());
    Id block = 1;
    auto strip = [&](Id id) { return code[id].op == Op::narrow32 && facts[id].proved ? code[id].a : id; };
    using enum Op;
    for (Id i = 1; i < code.size(); ++i) {
        auto v = code[i];
        if (v.op >= range && v.op <= again)
            block = i + 1;
        if (v.op == read && facts[i].proved && code[facts[i].index].op != local) {
            auto port = uint64_t(code[v.a].value);
            const auto& at = facts[i];
            if (port < plan.inputs.size() && plan.inputs[size_t(port)].type == loop::Element::u8)
                result[i] = {v.a, at.index, at.displacement, 1, 0, false, {i}, at.scale, true};
        }
        if (v.op == narrow8) {
            auto diff = code[v.a];
            if (diff.op != sub || code[diff.b].op != literal || code[diff.b].value < 0 ||
                code[diff.b].value > 127)
                continue;
            auto load = code[diff.a];
            auto& at = facts[diff.a];
            if (load.op != read || !at.proved || code[at.index].op == local)
                continue;
            auto port = uint64_t(code[load.a].value);
            if (port >= plan.inputs.size() || plan.inputs[size_t(port)].type != loop::Element::u8)
                continue;
            result[i] = {load.a, at.index, at.displacement, 1, unsigned(code[diff.b].value),
                         false,  {i},      at.scale};
        }
        if (v.op != add || !facts[i].proved)
            continue;
        auto a = strip(v.a), b = strip(v.b);
        if (code[b].op == mul)
            std::swap(a, b);
        auto scale = code[a];
        if (scale.op != mul || !facts[a].proved || code[scale.b].op != literal)
            continue;
        auto x = strip(scale.a);
        // In a base-256 little-endian word the right hand, unscaled
        // part occupies the lower address. Decimal runs start high.
        bool binary = result[x].binary;
        auto& l = result[binary ? b : x];
        auto& r = result[binary ? x : b];
        int radix = binary ? 256 : 10;
        if ((l.width != 1 && l.width != 2) || l.width != r.width || l.binary != r.binary ||
            code[scale.b].value != (l.width == 1 ? radix : radix * radix) || l.base != r.base ||
            l.index != r.index || l.shift != r.shift || l.bias != r.bias ||
            int64_t(l.displacement) + l.width != r.displacement || l.pieces[0] < block || r.pieces[0] < block)
            continue;
        auto& group = result[i];
        group = l;
        group.covered = false;
        for (unsigned j = 0; j < r.width; ++j)
            group.pieces[group.width++] = r.pieces[j];
        l.covered = r.covered = true;
    }
    return result;
}
} // namespace hap::x64::loops::proof
