#include "transform/loops/paths.hpp"

namespace hap::transform::loops::paths {
namespace {
using namespace forms;
unsigned bounded(Node n, unsigned limit = 65536) {
    auto x = n.integer();
    require(x && *x >= 1 && *x <= limit);
    return unsigned(*x);
}
Node view(Node n) {
    pair(n, "hp_reshape");
    return n[1];
}
// Prove the row-major partition of one little-endian word stream.
// The header, both matrix extents and their split point must agree.
Relation decode(const ProgramGraph& graph, Node rule, std::string requests) {
    require(rule.is("hp_rule_c") && dimensions(rule[2], "u8") == 1);
    auto& owner = graph.callee(rule);
    auto fields = forms::fields(expression(owner));
    auto rows = get(fields, requests);
    require(fields.size() == 2);
    fields.erase(requests);
    auto [table, adj] = *fields.begin();
    auto network = forms::fields(adj);
    require(network.size() == 1);
    auto [edges, links] = *network.begin();
    auto select = pair(view(links), "hp_select");
    auto shape = strand(links[0]);
    require(shape.size() == 2);
    auto size = pair(shape[0], "hp_select");
    auto degree = bounded(shape[1], 64);
    auto words = pair(select[0], "hp_add");
    auto start = [&](Node offset) {
        pair(offset, "hp_add");
        auto count = pair(offset[1], "hp_mul");
        require(offset[0].integer() == 1 && count[0].integer() == degree && count[1] == size);
    };
    auto slice = pair(select[1], "hp_range");
    require(size[0] == words && size[1].integer() == 0 && slice[0].integer() == 1);
    start(slice[1]);
    auto rest = pair(view(rows), "hp_drop");
    require(rest[1] == words);
    start(rest[0]);
    auto axes = strand(rows[0]);
    require(axes.size() == 2 && axes[1].integer() == 3);
    auto chunks = pair(axes[0], "hp_mul");
    auto batch = bounded(chunks[0], 64);
    require(chunks[1] == size);
    auto pick = [&](Node value) {
        auto column = pair(plain(value, "hp_widen"), "hp_select");
        require(column[0] == owner[3]);
        return column[1];
    };
    auto low = pair(pick(words[0]), "hp_mul");
    auto count = pair(plain(plain(low[1], "hp_iota"), "hp_floor"), "hp_div");
    require(low[0].integer() == 2 && count[1].integer() == 2 && plain(count[0], "hp_length") == owner[3]);
    auto high = pair(words[1], "hp_mul");
    auto odd = pair(pick(high[1]), "hp_add");
    require(high[0].integer() == 256 && odd[0] == low && odd[1].integer() == 1);
    return {degree, batch, table, requests, edges};
}
void encoder(const ProgramGraph& graph, Node rule) {
    pure(rule, false);
    auto& body = graph.callee(rule);
    auto bytes = packed(expression(body), Type::u8);
    auto split = plain(plain(bytes, "hp_ravel"), "hp_transpose");
    auto joined = pair(view(split), "hp_join");
    auto axes = strand(split[0]);
    require(axes.size() == 2 && axes[0].integer() == 2 && plain(axes[1], "hp_length") == body[3]);
    auto lo = pair(joined[0], "hp_residue");
    auto hi = pair(plain(joined[1], "hp_floor"), "hp_div");
    require(lo[0].integer() == 256 && lo[1] == body[3] && hi[1].integer() == 256 && hi[0] == body[3]);
}
struct Protocol {
    const ProgramGraph& graph;
    const Scope& root;
    const Scope& step;
    std::string output, cache, key, begin, end;
    Requests req;
    Node decoded, ranking;
    std::array<std::string, 3> tags;
    void read_rows(Node n) {
        require(n.is("hp_rank") && !n[0] && n[1].is("hp_field"));
        ranking = n[2];
        require(ranking.is("hp_with") && ranking[0].is("hp_with") && ranking[0][0].is("hp_with") &&
                !ranking[0][0][0] && ranking.find("left").integer() == 1 &&
                ranking.find("right").integer() == 1);
        decoded = n[1][0];
        require(decoded.is("hp_call") && !decoded[1]);
        req.network = decode(graph, decoded[0].resolve(), std::string(n[1].label()));
    }
    unsigned index(Node n) {
        auto name = member(n, step[3]);
        auto place = std::ranges::find(tags, name);
        require(place != tags.end());
        return unsigned(place - tags.begin());
    }
    void row(Node payload) {
        require(payload.is("hp_call") && !payload[1]);
        encoder(graph, payload[0].resolve());
        auto pieces = pair(payload[2], "hp_join");
        auto trace = pieces[1];
        require(trace.is("hp_call") && trace[2] == step[3] && trace[1].is("hp_field") &&
                trace[1].label() == req.network.table && trace[1][0].resolve() == decoded);
        req.route = traversal(graph, trace[0].resolve(), req.network);
        tags = {req.route.from, req.route.to, req.route.excluded};
        auto header = strand(pieces[0]);
        require(header.size() == 4 && plain(header[3], "hp_length") == trace);
        auto select = ranking.find("verb").resolve();
        pure(select, false);
        auto& get_row = graph.callee(select);
        auto columns = forms::fields(expression(get_row));
        require(columns.size() == 3);
        for (unsigned k = 0; k < 3; ++k) {
            auto field = pair(get(columns, tags[k]), "hp_select");
            auto position = field[1].integer();
            require(field[0] == get_row[3] && position && *position >= 0 && *position < 3);
            req.inputs[k] = unsigned(*position);
            req.outputs[k] = index(header[k]);
        }
    }
    void hash(Node n, unsigned depth = 0) {
        require(depth < 8);
        if (n.is("hp_add")) {
            pair(n, "hp_add");
            hash(n[0], depth + 1);
            hash(n[1], depth + 1);
        } else if (n.is("hp_mul")) {
            pair(n, "hp_mul");
            req.multipliers[index(n[1])] += bounded(n[0]);
        } else
            ++req.multipliers[index(n)];
    }
    Node hit(Node test, Node answer) {
        pair(test, "hp_same");
        require(test[1] == step[3] && test[0].is("hp_field"));
        auto lookup = pair(test[0][0], "hp_select");
        key = member(test[0], lookup);
        cache = member(lookup[0], step[2]);
        auto slot = pair(lookup[1], "hp_residue");
        req.slots = bounded(slot[0]);
        hash(slot[1]);
        pair(answer, "hp_union");
        auto members = forms::fields(answer[1]);
        require(answer[0] == step[2] && members.size() == 1);
        auto append = pair(get(members, output), "hp_join");
        auto previous = pair(append[1], "hp_select");
        require(member(append[0], step[2]) == output && member(previous[0], step[2]) == output);
        auto slice = pair(previous[1], "hp_range");
        begin = member(slice[0], lookup);
        end = member(slice[1], lookup);
        require(key != begin && key != end && begin != end && cache != output);
        return slot;
    }
    void seed(Node n) {
        auto init = forms::fields(n);
        auto bytes = get(init, output);
        require(init.size() == 2 && bytes.is("hp_text") && bytes.op().args[1].bits == 2 &&
                bytes.op().args[0].text.empty());
        auto slots = pair(get(init, cache), "hp_repeat");
        require(singleton(slots[0], Type::integer, req.slots));
        auto empty = forms::fields(single(slots[1]));
        require(empty.size() == 3 && get(empty, begin).integer() == 0 && get(empty, end).integer() == 0);
        auto fields = forms::fields(get(empty, key));
        require(fields.size() == 3);
        for (auto& name : tags)
            require(get(fields, name).integer() == -1);
    }
    LoopPlan prove(Node fold) {
        auto rule = step_rule(fold);
        require(rule.is("hp_rule_pc") && rule[4].is("hp_any"));
        read_rows(fold[1]);
        auto [test, yes, no] = choice(step);
        auto miss = forms::fields(no);
        auto append = pair(get(miss, output), "hp_join");
        require(miss.size() == 2 && member(append[0], step[2]) == output);
        row(append[1]);
        require(schema(rule[2]) == req.route.fields);
        auto slot = hit(test, yes);
        auto update = get(miss, cache);
        auto next = forms::fields(replacement(graph, update));
        require(member(update[1], step[2]) == cache && update[0] == slot && next.size() == 3 &&
                get(next, key) == step[3]);
        auto offset = [&](Node n) { require(member(plain(n, "hp_length"), step[2]) == output); };
        offset(get(next, begin));
        auto stop = pair(get(next, end), "hp_add");
        offset(stop[0]);
        require(plain(stop[1], "hp_length") == append[1]);
        seed(fold[0]);
        return search(req, formal(decoded[2], root));
    }
};
} // namespace
LoopPlan analyze(const ProgramGraph& graph, const Scope& root, Node answer) {
    require(answer.is("hp_field"));
    auto& step = graph.callee(step_rule(answer[0]));
    return Protocol{graph, root, step, std::string(answer.label()), {}, {}, {}, {}, {}, {}, {}, {}}.prove(
        answer[0]);
}
} // namespace hap::transform::loops::paths
