#include "transform/analysis.hpp"
#include <stdexcept>

namespace hap::transform {
namespace {
using namespace equations;
using enum OrderQuery;
Input vector_key(Node n, const Scope& root) {
    n = n.resolve();
    if (n.is("hp_check")) {
        require(n.scope == &root);
        n = checked(n, "i32", 1);
    }
    return formal(n, root);
}
void extent(Order& p, Node n, const Scope& root) {
    if (n.is("hp_length"))
        require(vector_key(plain(n, "hp_length"), root) == p.data);
    else
        p.extent = formal(n, root);
}
Node indexed(Node n, Node i) {
    require(n.is("hp_select") && n.label().empty() && n[1] == i);
    return n[0];
}
Node offset(Node n, int64_t k) {
    require(n.is("hp_add"));
    if (n[0].integer() == k)
        return n[1];
    require(n[1].integer() == k);
    return n[0];
}
Order pairs(const Scope& root, const Scope& step, Node total, Node range) {
    Order p;
    auto compare = plain(plain(total, "hp_length"), "hp_where");
    require(compare.is("hp_gt") || compare.is("hp_lt"));
    auto i = step[3];
    const bool swapped = compare[1].is("hp_select");
    auto x = indexed(compare[swapped ? 1 : 0], i);
    auto tail = compare[swapped ? 0 : 1];
    require(tail.is("hp_drop") && tail.label().empty() && offset(tail[0], 1) == i &&
            tail[1].resolve() == x.resolve());
    p.data = vector_key(x, root);
    p.reverse = swapped != compare.is("hp_lt");
    p.kind = discordance;
    extent(p, plain(range, "hp_iota"), root);
    return p;
}
Order increasing(const ProgramGraph& graph, const Scope& root, Node fold) {
    auto rule = step_rule(fold);
    pure(rule, true);
    auto start = fold[0];
    require(start.is("hp_check") && start[0].is("hp_stack") && !start[0][0] && start[1].is("hp_dimension") &&
            start[1].label() == ":" && start[1][1].integer() == 0 && dimensions(start[1][0], "i32") == 0);
    auto& step = graph.callee(rule);
    auto join = pair(expression(step), "hp_join");
    require(join[0] == step[2]);
    auto next = single(join[1]);
    require(next.is("hp_add"));
    auto swap = fixed(next[1], "i32", 1);
    require(fixed(next[swap ? 1 : 0], "i32", 1));
    auto best = pair(next[swap ? 0 : 1], "hp_fold_max");
    require(fixed(best[0], "i32", 0));
    auto filter = pair(best[1], "hp_select");
    require(filter[0] == step[2]);
    auto cmp = filter[1];
    require(cmp.is("hp_lt") || cmp.is("hp_gt"));
    bool swapped = cmp[1].is("hp_take");
    auto prefix = pair(cmp[swapped ? 1 : 0], "hp_take");
    require(prefix[0] == step[3]);
    Order p;
    p.data = vector_key(prefix[1], root);
    require(vector_key(indexed(cmp[swapped ? 0 : 1], step[3]), root) == p.data);
    p.reverse = swapped != cmp.is("hp_gt");
    p.kind = rising;
    extent(p, plain(fold[1], "hp_iota"), root);
    return p;
}
Order first_match(const Scope& root, const Scope& step, Node probes) {
    auto split = choice(step);
    require(split.test.is("hp_field") && split.test.label() == "exists" && split.yes.is("hp_field") &&
            split.yes.label() == "value" && split.yes[0] == split.test[0]);
    auto probe = pair(split.test[0], "hp_probe");
    auto name = probe[0];
    require(name.is("hp_text") && name.op().args[1].bits == 0 && name.op().args[0].text == "found");
    auto search = pair(probe[1], "hp_lookup");
    require(search[1].is("hp_flag") && search[1].op().args[0].bits == 1 && search[0].is("hp_equal"));
    auto test = search[0];
    if (test[1] != step[3])
        require(test[0] == step[3]);
    Order p;
    p.data = vector_key(test[test[1] == step[3] ? 0 : 1], root);
    p.probes = vector_key(probes, root);
    p.extent = formal(split.no, root);
    p.kind = first;
    return p;
}
Order recognize(const ProgramGraph& graph, const Scope& root) {
    auto end = expression(root);
    Order p;
    if (end.is("hp_length")) {
        p.data = vector_key(plain(plain(end, "hp_length"), "hp_unique"), root);
        return p;
    }
    if (end.is("hp_fold_max"))
        return increasing(graph, root, plain(end, "hp_fold_max"));
    auto terms = plain(end, "hp_fold_add");
    if (terms.is("hp_insert_up")) {
        p.data = vector_key(terms[0], root);
        p.probes = vector_key(terms[1], root);
        p.kind = boundaries;
        return p;
    }
    require(terms.is("hp_each") && !terms[0]);
    auto rule = terms[2];
    pure(rule, false);
    auto& step = graph.callee(rule);
    if (terms[1].is("hp_iota"))
        return pairs(root, step, expression(step), terms[1]);
    return first_match(root, step, terms[1]);
}
const char* description(const Order& x) {
    switch (x.kind) {
    case discordance:
        return "pair order via cumulative ranks";
    case rising:
        return "increasing lengths via minimal tails";
    case distinct:
        return "distinct count via bounded membership";
    case first:
        return "ordered first-position scan";
    case boundaries:
        return "insertion sum via cumulative ranks";
    }
    throw std::logic_error("unknown order query");
}
} // namespace
void order_queries(ir::Program& program) {
    equations::analyze<ir::Order>(program, "order", recognize, description);
}
} // namespace hap::transform
