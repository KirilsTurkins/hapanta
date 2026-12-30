#include "transform/loops/paths.hpp"
namespace hap::transform::loops::paths {
namespace {
using namespace forms;
struct Proof {
    const ProgramGraph& graph;
    const Relation& relation;
    const Scope& search;
    Route route;
    Node empty;
    std::string frontier, visited, parents;
    void network(Node type) {
        auto matrix = forms::fields(type.resolve());
        auto edges = get(matrix, relation.edges);
        require(matrix.size() == 1 && edges.is("hp_dimension") && edges.label() == ":" &&
                edges[1].integer() == relation.degree && dimensions(edges[0], "ℤ") == 1);
    }
    std::string variable(Node n) {
        require(n.is("hp_field") && n[0].resolve() == search[3]);
        auto name = std::string(n.label());
        require(get(route.fields, name) == Column{Type::integer, 0});
        return name;
    }
    void initial(Node state) {
        auto parts = forms::fields(state);
        require(parts.size() == 3);
        for (auto& [key, v] : parts) {
            if (v.is("hp_iota")) {
                require(member(plain(plain(v, "hp_iota"), "hp_length"), search[2]) == relation.edges);
                parents = key;
            } else {
                auto items = strand(v);
                require(variable(items[0]) == route.from);
                if (items.size() == 1)
                    frontier = key;
                else {
                    require(items.size() == 2 && variable(items[1]) == route.excluded);
                    visited = key;
                }
            }
        }
        require(!parents.empty() && !frontier.empty() && !visited.empty());
    }
    Node recursion(Node n) {
        require(n.is("hp_recur") && n[0].is("hp_self") && !n[1] && !n.op().args[4].bits);
        return n[2];
    }
    // A trace prepends exactly one parent until it reaches the root.
    void path(Node node) {
        pure(node, false);
        auto& body = graph.callee(node);
        auto call = expression(body);
        require(call.is("hp_call") && !call[1] && variable(single(call[2])) == route.to);
        auto rule = call[0].resolve();
        pure(rule, false);
        auto& trace = graph.callee(rule);
        auto [test, yes, no] = choice(trace);
        pair(test, "hp_equal");
        auto head = [&](Node n) {
            pair(n, "hp_select");
            require(n[0] == trace[3] && n[1].integer() == 0);
        };
        head(test[0]);
        require(variable(test[1]) == route.from && yes == trace[3]);
        auto extend = pair(recursion(no), "hp_join");
        auto next = pair(single(extend[0]), "hp_select");
        require(next[0].resolve() == body[3] && extend[1] == trace[3]);
        head(next[1]);
    }
    // Uniqueness followed by exclusion preserves the first candidate
    // order. Dividing the first position by the proven degree identifies
    // precisely the row that first discovered this vertex.
    void advance(Node node) {
        require(node.is("hp_rule_cc"));
        network(node[4]);
        auto state = schema(node[2]);
        require(state.size() == 3);
        for (auto& key : {parents, frontier, visited})
            require(get(state, key) == Column{Type::integer, -1});
        auto& body = graph.callee(node);
        auto [test, yes, no] = choice(body);
        pair(test, "hp_equal");
        require(test[0].integer() == 0);
        auto fresh = pair(plain(test[1], "hp_length"), "hp_without");
        auto candidates = plain(fresh[0], "hp_unique");
        auto gather = pair(plain(candidates, "hp_ravel"), "hp_select");
        require(member(gather[0], body[2]) == relation.edges && member(gather[1], body[3]) == frontier &&
                member(fresh[1], body[3]) == visited);
        pair(yes, "hp_union");
        auto exhausted = forms::fields(yes[1]);
        require(yes[0] == body[3] && exhausted.size() == 1 && get(exhausted, frontier) == fresh);
        auto fields = forms::fields(no);
        auto seen = pair(get(fields, visited), "hp_join");
        auto update = get(fields, parents);
        auto prior = pair(replacement(graph, update), "hp_select");
        require(fields.size() == 3 && get(fields, frontier) == fresh && member(seen[0], body[3]) == visited &&
                seen[1] == fresh && member(update[1], body[3]) == parents && update[0] == fresh &&
                member(prior[0], body[3]) == frontier);
        auto groups = pair(plain(prior[1], "hp_floor"), "hp_div");
        require(groups[1].integer() == relation.degree);
        auto positions = groups[0];
        require(positions.is("hp_each") && !positions[0]);
        auto find = pair(positions[1], "hp_lookup");
        require(find[0] == candidates && find[1] == fresh);
        auto first = positions[2].resolve();
        pure(first, false);
        auto& get_index = graph.callee(first);
        require(member(expression(get_index), get_index[3]) == "found");
    }
    void explore(Node rule) {
        pure(rule, false);
        auto& body = graph.callee(rule);
        auto d = branches(body);
        require(d.arms.size() == 2);
        auto exhausted = pair(d.arms[0].test, "hp_equal");
        require(exhausted[0].integer() == 0 &&
                member(plain(exhausted[1], "hp_length"), body[3]) == frontier &&
                d.arms[0].answer.resolve() == empty);
        auto reached = pair(d.arms[1].test, "hp_member");
        auto answer = d.arms[1].answer;
        require(variable(reached[0]) == route.to && member(reached[1], body[3]) == frontier &&
                answer.is("hp_call") && !answer[1] && member(answer[2], body[3]) == parents);
        path(answer[0].resolve());
        auto next = recursion(d.last);
        require(next.is("hp_call") && next[1].resolve() == search[2] && next[2] == body[3]);
        advance(next[0].resolve());
    }
    Route prove(Node rule) {
        require(rule.is("hp_rule_cc"));
        network(rule[4]);
        route.fields = schema(rule[2]);
        auto [test, yes, no] = choice(search);
        pair(test, "hp_or");
        auto blocked = pair(test[0], "hp_equal"), other = pair(test[1], "hp_equal");
        route.from = variable(blocked[0]);
        route.to = variable(other[0]);
        route.excluded = variable(blocked[1]);
        require(variable(other[1]) == route.excluded && route.fields.size() == 3 && route.from != route.to &&
                route.from != route.excluded && route.to != route.excluded);
        empty = yes;
        require(yes.is("hp_check") && yes[0].is("hp_stack") && !yes[0][0] && yes[1].is("hp_dimension") &&
                yes[1].label() == ":" && yes[1][1].integer() == 0 && !dimensions(yes[1][0], "ℤ"));
        require(no.is("hp_call") && !no[1]);
        initial(no[2]);
        explore(no[0].resolve());
        return route;
    }
};
} // namespace
Route traversal(const ProgramGraph& graph, Node rule, const Relation& relation) {
    return Proof{graph, relation, graph.callee(rule), {}, {}, {}, {}, {}}.prove(rule);
}
LoopPlan direct(const ProgramGraph& graph, const Scope& scope) {
    auto node = scope.constructor;
    require(node.is("hp_rule_cc"));
    auto schema = forms::fields(node[4].resolve());
    require(schema.size() == 1);
    auto& [key, form] = *schema.begin();
    auto width = form[1].integer();
    require(width && *width > 0 && *width <= 64);
    Relation net{unsigned(*width), 0, {}, {}, key};
    Requests req{net, traversal(graph, node, net)};
    return search(req, {2, key});
}
} // namespace hap::transform::loops::paths
