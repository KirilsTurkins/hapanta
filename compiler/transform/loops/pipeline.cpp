#include "transform/loops/pipeline.hpp"
#include <set>

namespace hap::transform::loops::pipeline {
using enum Code;
std::vector<Window> windows(const Steps& code) {
    std::vector<Window> out;
    unsigned depth = 0;
    for (Ref i = 1; i < code.size(); ++i) {
        auto op = code[i].op;
        if (!depth && op == range)
            out.push_back({i, 0});
        if (op == range || op == when || op == repeat)
            ++depth;
        if (op == next || op == end || op == again)
            --depth;
        if (!depth && op == next)
            out.back().last = i;
    }
    return out;
}

namespace {
// A producer appends one element to every output column in the
// accepted arm. Run the downstream fold there, in the same order,
// forwarding values while their representations are still known.
bool consume(LoopPlan& plan, Window a, Window b) {
    auto& code = plan.code;
    auto length = code[b.first].a;
    if (a.last - a.first < 6 || code[a.last - 1].op != end || length != a.last + 1 ||
        code[length].op != copy || code[a.last - 2].op != assign)
        return false;
    auto count = code[length].a;
    auto increment = code[a.last - 3];
    if (count >= a.first || code[count].op != local || code[code[count].a] != LoopStep{literal} ||
        increment.op != add || increment.a != count || code[increment.b] != LoopStep{literal, 0, 0, 0, 1} ||
        code[a.last - 2] != LoopStep{assign, count, a.last - 3})
        return false;
    for (auto j = count + 1; j < a.first; ++j)
        if (code[j].op == assign && code[j].a == count)
            return false;
    std::map<Ref, Ref> values;
    Access source, between, sink;
    bool accepted = false;
    for (auto j = a.first + 1; j < a.last - 3; ++j) {
        auto v = code[j];
        source.add(code, j);
        if (v.op == when) {
            if (accepted)
                return false;
            accepted = true;
        } else if (v.op == range || v.op == otherwise || v.op == end || v.op == assign)
            return false;
        else if (v.op == write) {
            auto type = plan.element(unsigned(code[v.a].value));
            if (!accepted || v.b != count ||
                !(type == Type::i64 || type == Type::integer ||
                  (type == Type::i32 && code[v.c].op == narrow32) ||
                  (type == Type::u8 && code[v.c].op == narrow8)) ||
                !values.emplace(v.a, v.c).second)
                return false;
        }
    }
    if (!source.valid || !accepted || !source.writes || (source.writes & source.reads))
        return false;
    std::set<Ref> seeds;
    for (auto j = length + 1; j < b.first; ++j) {
        between.add(code, j);
        auto v = code[j];
        auto op = v.op;
        for (auto id : {v.a, v.b, v.c})
            if (seeds.contains(id))
                return false;
        if (op == local) {
            if (v.a >= a.first || code[v.a].op != literal)
                return false;
            seeds.insert(j);
        }
        if (op == assign || op == when || op == range)
            return false;
    }
    for (auto j = b.first + 1; j < b.last; ++j) {
        auto v = code[j];
        sink.add(code, j);
        if (v.op == range || (v.op == assign && !seeds.contains(v.a)) || v.op == local)
            return false;
        if (v == LoopStep{lt, b.first, length})
            continue;
        for (auto id : {v.a, v.b, v.c})
            if (id == count || (id >= a.first && id < b.first && !seeds.contains(id)))
                return false;
        if (v.op == read && values.contains(v.a) && v.b != b.first)
            return false;
    }
    if (!sink.valid || !between.valid || !(source.writes & sink.reads) ||
        ((source.all() | between.all()) & sink.writes) || (between.writes & sink.reads))
        return false;
    Rewrite out(code);
    auto cursor = a.last - 3;
    out.copy_until(1, a.first);
    for (auto seed : seeds)
        out.insert(seed, out.step(seed));
    out.copy_until(a.first, cursor);
    out.ids[b.first] = out.ids[count];
    for (auto j = b.first + 1; j < b.last; ++j) {
        auto v = code[j];
        if (v == LoopStep{lt, b.first, length})
            out.ids[j] = out.ids[increment.b];
        else if (v.op == read && values.contains(v.a))
            out.ids[j] = out.ids[values.at(v.a)];
        else
            out.insert(j, out.step(j));
    }
    for (auto j = cursor; j < b.first; ++j)
        if (!seeds.contains(j))
            out.insert(j, out.step(j));
    out.copy_until(b.last + 1, unsigned(code.size()));
    plan.code = std::move(out.out);
    release_private(plan, source.writes);
    require(plan.valid());
    return true;
}
} // namespace

void connect(LoopPlan& plan) {
    if (plan.recursive || !plan.aggregates.empty() || plan.format.columns)
        return;
    auto rows = windows(plan.code);
    for (auto j = rows.size(); j > 1; --j) {
        if (!consume(plan, rows[j - 2], rows[j - 1]))
            continue;
        plan.description += ", streamed fold";
        rows = windows(plan.code);
        if (j >= 3 && inline_filter(plan, rows[j - 3], rows[j - 2]))
            plan.description += ", forwarded decisions";
        simplify(plan);
        return;
    }
}
} // namespace hap::transform::loops::pipeline
