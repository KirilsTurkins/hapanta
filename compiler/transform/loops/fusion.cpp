#include "transform/loops/rewrite.hpp"
#include <numeric>
#include <tuple>

namespace hap::transform::loops {
namespace {
using enum Code;
bool expression(Code op) {
    return (op >= add && op <= narrow8) || op == check || op == copy;
}
struct Map {
    Ref first, last;
    unsigned written = 0, indirect = 0;
};
// Equal lengths are insufficient. Any cross-row read of one of
// the outputs would constrain the order of whole passes.
Map column(const Steps& code, Ref i) {
    Map out{i, i};
    if (i >= code.size() || code[i].op != range)
        return {};
    for (auto j = i + 1; j < code.size(); ++j) {
        auto v = code[j];
        if (v.op == next) {
            out.last = j;
            return out;
        }
        if (v.op == write) {
            auto bit = 1u << code[v.a].value;
            if (v.b != i || (out.written & bit))
                return {};
            out.written |= bit;
        } else if (v.op == read) {
            if (v.b != i)
                out.indirect |= 1u << code[v.a].value;
        } else if (!expression(v.op))
            return {};
    }
    return {};
}

struct Filter {
    Ref index = 0, count = 0, write_at = 0, size = 0;
    unsigned selected = 0, reads = 0;
};
// A stable selection writes consecutive output ordinals starting at
// zero. Only its final size can be observed outside the selection.
Filter selection(const Steps& code, Ref i) {
    auto count = i - 1;
    if (code[count].op == copy)
        --count;
    if (code[count].op != local || code[code[count].a] != LoopStep{literal})
        return {};
    Filter f;
    for (auto j = i + 1; j + 6 < code.size(); ++j) {
        auto v = code[j];
        if (v.op == read)
            f.reads |= 1u << code[v.a].value;
        else if (v.op == when) {
            auto save = code[j + 1], increment = code[j + 2];
            if (save.op != write || save.b != count || save.c != i || increment.op != add ||
                increment.a != count || code[increment.b] != LoopStep{literal, 0, 0, 0, 1} ||
                code[j + 3] != LoopStep{assign, count, j + 2} || code[j + 4].op != end ||
                code[j + 5].op != next || code[j + 6] != LoopStep{copy, count})
                return {};
            f.index = i;
            f.count = count;
            f.write_at = j + 1;
            f.size = j + 6;
            f.selected = 1u << code[save.a].value;
            if (f.selected & f.reads)
                return {};
            return f;
        } else if (!expression(v.op))
            return {};
    }
    return {};
}

// A forwarded value replaces the private slot only if the physical
// store and reload lose no bits. The index of a range fits in i32
// because all native iteration counts are bounded by loop::fuel.
struct Combine : Rewrite {
    const LoopPlan& plan;
    using Key = std::tuple<Code, Ref, Ref, Ref, int64_t>;
    std::map<Key, Ref> seen;
    unsigned maps = 0, filters = 0, fused = 0;
    explicit Combine(const LoopPlan& p) : Rewrite(p.code), plan(p) {}
    void share(Ref i) {
        auto v = step(i);
        if (v.op == write) {
            auto key = Key{read, v.a, v.b, 0, 0};
            auto t = plan.element(unsigned(out[v.a].value));
            if (t == Type::integer || t == Type::i64 ||
                (t == Type::i32 && (out[v.c].op == range || out[v.c].op == narrow32)) ||
                (t == Type::u8 && out[v.c].op == narrow8))
                seen[key] = v.c;
            else
                seen.erase(key);
        } else {
            auto key = Key{v.op, v.a, v.b, v.c, v.value};
            auto [at, fresh] = seen.emplace(key, unsigned(out.size()));
            if (!fresh) {
                ids[i] = at->second;
                return;
            }
        }
        insert(i, v);
    }
    Ref group(Ref start) {
        auto f = selection(code, start);
        auto i = f.index ? f.size + 1 : start;
        std::vector<Map> parts;
        unsigned written = f.selected, indirect = f.reads;
        Ref count = f.size ? f.size : code[i].a;
        while (i < code.size()) {
            while (i < code.size() && expression(code[i].op))
                ++i;
            auto part = column(code, i);
            if (!part.written || code[i].a != count || (written & part.written) ||
                ((written | part.written) & (indirect | part.indirect)))
                break;
            if (f.index) {
                // Earlier scalar guards and maps may not refer to a
                // partially constructed count or any other filter state.
                auto begin = parts.empty() ? f.size + 1 : parts.back().last + 1;
                for (auto j = begin; j < part.last; ++j) {
                    if (j == part.first)
                        continue;
                    auto v = code[j];
                    for (auto id : {v.a, v.b, v.c})
                        if (id >= f.count && id <= f.size)
                            return start;
                }
            }
            written |= part.written;
            indirect |= part.indirect;
            parts.push_back(part);
            i = part.last + 1;
        }
        if (parts.size() < (f.index ? 1u : 2u))
            return start;
        // Intervening pure, scalar checks move before the loop. A failed
        // check discards all scratch and replays the original equation.
        auto from = f.index ? f.size + 1 : start;
        for (auto p : parts) {
            copy_until(from, p.first);
            from = p.last + 1;
        }
        seen.clear();
        if (f.index) {
            copy_until(start, f.write_at);
            share(f.write_at);
            ++filters;
        } else
            insert(start, step(start));
        auto row = f.index ? ids[f.count] : ids[start];
        for (auto p : parts) {
            ids[p.first] = row;
            for (auto j = p.first + 1; j < p.last; ++j)
                share(j);
        }
        if (f.index)
            copy_until(f.write_at + 1, f.size + 1);
        else
            insert(parts.back().last, {next});
        fused |= written;
        maps += unsigned(parts.size());
        return from;
    }
    void run() {
        for (Ref i = 1; i < code.size();) {
            if (code[i].op == range) {
                auto after = group(i);
                if (after > i) {
                    i = after;
                    continue;
                }
            }
            insert(i, step(i));
            ++i;
        }
    }
};

} // namespace

// Drop only arrays without any surviving observer. The scalar checks
// that established their original element representations stay live.
void release_private(LoopPlan& plan, unsigned fused) {
    // All reads from a forwarded column may have gone away even
    // though its capacity remains in a checked length comparison.
    // Reuse an equal extent from a surviving owner when possible.
    auto base = unsigned(plan.inputs.size());
    auto same = [](Space a, Space b) {
        return a.constant == b.constant && a.scale == b.scale && a.divisor == b.divisor && a.port == b.port &&
               a.minimum == b.minimum && a.maximum == b.maximum;
    };
    for (auto& v : plan.code) {
        if (v.op != Code::field || v.value < base || !(fused & (1u << v.value)))
            continue;
        for (unsigned j = 0; j < plan.work.size(); ++j)
            if (!(fused & (1u << (base + j))) && same(plan.work[j], plan.work[size_t(v.value) - base])) {
                v.value = base + j;
                break;
            }
    }
    unsigned used = ~fused, written = 0;
    for (auto v : plan.code) {
        if (v.op == read)
            used |= 1u << plan.code[v.a].value;
        if (v.op == write) {
            auto bit = 1u << plan.code[v.a].value;
            used |= bit & written;
            written |= bit;
        }
        for (auto id : {v.a, v.b, v.c})
            if (plan.code[id].op == field)
                used |= 1u << plan.code[id].value;
    }
    for (auto& op : plan.spans) {
        if (op.reads())
            used |= 1u << op.src;
        if (op.writes() || op.kind == ByteSpan::Kind::compare)
            used |= 1u << op.dst;
    }
    for (auto& x : plan.outputs)
        if (x.space != loop::port_limit)
            used |= 1u << (base + x.space);
    std::vector<unsigned> ports(base + plan.work.size());
    std::iota(ports.begin(), ports.begin() + base, 0u);
    std::vector<Space> work;
    for (unsigned j = base; j < ports.size(); ++j)
        if (used & (1u << j)) {
            ports[j] = base + unsigned(work.size());
            work.push_back(plan.work[j - base]);
        }
    if (work.size() == plan.work.size())
        return;
    Rewrite result(plan.code);
    for (Ref i = 1; i < plan.code.size(); ++i) {
        auto v = plan.code[i];
        if (v.op == write && !(used & (1u << plan.code[v.a].value)))
            continue;
        v = result.step(i);
        if (v.op == address || v.op == field) {
            if (v.value >= base && !ports[size_t(v.value)])
                continue;
            v.value = ports[size_t(v.value)];
        }
        result.insert(i, v);
    }
    for (auto& x : plan.outputs)
        if (x.space != loop::port_limit)
            x.space = ports[x.space + base] - base;
    for (auto& op : plan.spans) {
        if (op.reads())
            op.src = ports[op.src];
        if (op.writes() || op.kind == ByteSpan::Kind::compare)
            op.dst = ports[op.dst];
    }
    plan.code = std::move(result.out);
    plan.work = std::move(work);
}
void combine_maps(LoopPlan& plan) {
    if (plan.work.size() < 2 || plan.format.columns || !plan.aggregates.empty() || !plan.spans.empty() ||
        std::ranges::any_of(plan.code,
                            [](auto v) { return v.op == Code::successor || v.op == Code::gcd_sum; }))
        return;
    Combine combined(plan);
    combined.run();
    if (!combined.maps)
        return;
    plan.code = std::move(combined.out);
    release_private(plan, combined.fused);
    require(plan.valid());
    if (!plan.description.empty())
        plan.description += ", ";
    plan.description += std::to_string(combined.maps) + " fused column maps";
    if (combined.filters)
        plan.description += " over stable selection";
}
} // namespace hap::transform::loops
