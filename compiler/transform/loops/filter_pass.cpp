#include "transform/loops/pipeline.hpp"

namespace hap::transform::loops::pipeline {
namespace {
using enum Code;

// An earlier loop must write exactly one tag for every input row.
// The two arms of a choice are checked independently, including an
// implicit fallthrough path when there is no else arm.
struct Tags {
    struct Branch {
        bool incoming, yes = false, split = false;
    };
    Ref array;
    std::map<Ref, unsigned> at;
    bool complete(const Steps& code, Window source) {
        bool set = false;
        std::vector<Branch> branches;
        for (auto j = source.first + 1; j < source.last; ++j) {
            auto v = code[j];
            if (v.op == when)
                branches.push_back({set});
            if (v.op == otherwise) {
                auto& b = branches.back();
                b.yes = set;
                b.split = true;
                set = b.incoming;
            }
            if (v.op == end) {
                auto b = branches.back();
                branches.pop_back();
                if (set != (b.split ? b.yes : b.incoming))
                    return false;
            }
            if (v.op == write && v.a == array) {
                auto value = code[v.c];
                if (set || v.b != source.first || value.op != literal || value.value < 0 || value.value > 255)
                    return false;
                set = true;
                at.emplace(j, unsigned(value.value));
            }
        }
        return set;
    }
};

// Evaluate only a pure predicate on the tag. A remaining shape
// check, read or arithmetic operation disables this substitution.
struct Predicate {
    const Steps& code;
    Window loop;
    Ref input = 0, guard = 0;
    bool match() {
        for (auto j = loop.first + 1; j < loop.last; ++j) {
            auto v = code[j];
            if (v.op == when) {
                guard = j;
                return input && v.a > input;
            }
            if (v.op == read && v.b == loop.first && !input) {
                input = j;
                continue;
            }
            if (!input) {
                if (v == LoopStep{lt, loop.first, code[loop.first].a} ||
                    (v.op == ge && v.a == loop.first && code[v.b] == LoopStep{literal}))
                    continue;
                if (v.op == check && v.a == j - 1 && j > loop.first + 1 && code[v.a].op != check)
                    continue;
                return false;
            }
            if (v.op < bit_and || v.op > ge)
                return false;
            for (auto arg : {v.a, v.b})
                if (arg < input && code[arg].op != literal)
                    return false;
        }
        return false;
    }
    bool accepts(unsigned value) const {
        std::vector<int64_t> row(guard - input);
        row[0] = value;
        auto get = [&](Ref x) { return x < input ? code[x].value : row[x - input]; };
        for (auto i = input + 1; i < guard; ++i) {
            auto v = code[i];
            auto a = get(v.a), b = get(v.b);
            auto& out = row[i - input];
            switch (v.op) {
            case equal:
                out = a == b;
                break;
            case ne:
                out = a != b;
                break;
            case lt:
                out = a < b;
                break;
            case le:
                out = a <= b;
                break;
            case gt:
                out = a > b;
                break;
            case ge:
                out = a >= b;
                break;
            case bit_and:
                out = a & b;
                break;
            case bit_or:
                out = a | b;
                break;
            case bit_xor:
                out = a ^ b;
                break;
            default:
                throw Decline{};
            }
        }
        return get(code[guard].a) != 0;
    }
};
} // namespace

bool inline_filter(LoopPlan& plan, Window a, Window b) {
    auto& code = plan.code;
    Predicate predicate{code, b};
    if (code[a.first].a != code[b.first].a || code[b.last - 1].op != end || !predicate.match())
        return false;
    Tags tags{code[predicate.input].a};
    auto port = unsigned(code[tags.array].value);
    if (plan.element(port) != Type::u8)
        return false;
    Access source, sink;
    for (auto j = a.first + 1; j < a.last; ++j) {
        source.add(code, j);
        if (code[j].op == range || code[j].op == assign)
            return false;
    }
    if (!source.valid || !tags.complete(code, a))
        return false;
    // The filter's initial state and its scalar preconditions may
    // depend on extents, never on a result computed by the producer.
    for (auto j = a.last + 1; j < b.first; ++j) {
        auto op = code[j].op;
        if (op != local && op != check && (op < equal || op > ge))
            return false;
    }
    auto begin = predicate.guard + 1, end_at = b.last - 1;
    unsigned depth = 1;
    for (auto j = begin; j < end_at; ++j) {
        auto v = code[j];
        sink.add(code, j);
        if (v.op == when)
            ++depth;
        if (v.op == end || v.op == otherwise) {
            if (depth <= 1)
                return false;
            if (v.op == end)
                --depth;
        }
        if (v.op == range || (v.op == assign && v.a <= a.last))
            return false;
        for (auto arg : {v.a, v.b, v.c})
            if (arg > b.first && arg < begin)
                return false;
    }
    if (!sink.valid || depth != 1 || (sink.writes & source.all()) || (source.writes & sink.reads))
        return false;
    Rewrite out(code);
    out.copy_until(1, a.first);
    out.copy_until(a.last + 1, b.first);
    out.insert(a.first, out.step(a.first));
    out.ids[b.first] = out.ids[a.first];
    for (auto j = a.first + 1; j < a.last; ++j) {
        out.insert(j, out.step(j));
        auto mark = tags.at.find(j);
        if (mark != tags.at.end() && predicate.accepts(mark->second)) {
            if (out.out.size() + end_at - begin > 8192)
                return false;
            out.copy_until(begin, end_at);
        }
    }
    out.insert(a.last, {next});
    out.copy_until(b.last + 1, unsigned(code.size()));
    if (out.out.size() > 8192)
        return false;
    plan.code = std::move(out.out);
    require(plan.valid());
    return true;
}
} // namespace hap::transform::loops::pipeline
