#include "transform/loops/terms.hpp"

namespace hap::transform::loops {
namespace {
// Prove a function parameter has just one origin. A factory can be
// captured by another closure. Follow that capture only while every
// use is still visible, through the exact record slot that carried it.
struct Bindings {
    const ProgramGraph& graph;
    unsigned budget = 0;
    template <class F> void uses(Node n, F apply) {
        require(n && ++budget <= 256);
        for (auto& step : n.scope->fn->code)
            for (size_t k = 0; k < step.args.size(); ++k)
                if (flow::value(step, k) == n.id) {
                    require(step.action == Action::call && step.result);
                    apply((*n.scope)[step.result], k);
                }
    }
    void escapes(Node fields, std::string_view key, std::vector<Node>& sites) {
        uses(fields, [&](Node use, size_t k) {
            if (k == 0 && use.is("hp_with")) {
                require(use.label() != key);
                escapes(use, key, sites);
                return;
            }
            require(k == 1);
            auto& target = graph.callee(use);
            uses(target[1], [&](Node read, size_t arg) {
                require(arg == 0 && read.is("hp_field"));
                if (read.label() == key)
                    calls(read, sites);
            });
        });
    }
    void calls(Node n, std::vector<Node>& sites) {
        uses(n, [&](Node use, size_t k) {
            if (k == 0 && use.is("hp_call") && !use[1]) {
                require(sites.size() < 64);
                sites.push_back(use[2]);
            } else {
                require(k == 1 && use.is("hp_with") && !use.label().empty());
                escapes(use, use.label(), sites);
            }
        });
    }
    Node bound(Node n, unsigned depth = 0) {
        require(depth < 16);
        n = n.resolve();
        if (n.is("hp_function") || n.op().target.starts_with("hp_rule_"))
            return n;
        std::string_view key;
        if (n.is("hp_field")) {
            key = n.label();
            n = n[0];
            require(!key.empty());
        }
        require(n.id == 3);
        auto factory = n.scope->constructor;
        require(factory.is("hp_rule_p") && &graph.callee(factory) == n.scope && !n.scope->fn->visible);
        require(std::ranges::none_of(
            n.scope->fn->code, [](auto& op) { return op.target == "hp_self" || op.target == "hp_recur"; }));
        std::vector<Node> sources;
        calls(factory, sources);
        require(!sources.empty());
        Node answer;
        for (auto x : sources) {
            x = x.resolve();
            if (!key.empty()) {
                require(x.is("hp_record"));
                x = x[0].find(key);
            }
            auto value = bound(x, depth + 1);
            require(!answer || answer == value);
            answer = value;
        }
        return answer;
    }
};
} // namespace
Node unique_function(const ProgramGraph& graph, Node n) {
    return Bindings{graph}.bound(n);
}
Node Analysis::bound_function(Node n) {
    auto rule = unique_function(graph, n);
    ++bindings;
    return rule;
}
} // namespace hap::transform::loops
