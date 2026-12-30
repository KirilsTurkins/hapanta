#include "transform/loops/lines.hpp"

namespace hap::transform::loops::lines {
using namespace forms;
Index delimiters(const ProgramGraph& graph, Node rule) {
    pure(rule, false);
    auto& reader = graph.callee(rule);
    auto outputs = forms::fields(expression(reader));
    require(outputs.size() == 3);
    Index index;
    Node stops;
    for (auto& [key, v] : outputs) {
        if (v == reader[3])
            index.source = key;
        if (v.is("hp_where")) {
            stops = v;
            index.ends = key;
        }
        if (v.is("hp_join"))
            index.starts = key;
    }
    auto test = pair(plain(stops, "hp_where"), "hp_equal");
    require(test[0] == reader[3] && !index.source.empty());
    index.delimiter = uint8_t(number(test[1], Type::u8));
    auto starts = pair(get(outputs, index.starts), "hp_join");
    auto next = pair(starts[1], "hp_add");
    auto prior = pair(next[1], "hp_drop");
    require(singleton(starts[0], Type::integer) && next[0].integer() == 1 && prior[0].integer() == -1 &&
            prior[1] == stops);
    index.schema = {{index.source, {Type::u8, -1}},
                    {index.starts, {Type::integer, -1}},
                    {index.ends, {Type::integer, -1}}};
    return index;
}
namespace {
struct Key {
    const ProgramGraph& graph;
    const Index& index;
    const Scope& body;
    Filter& result;
    unsigned steps = 0;
    void digit(Node n, unsigned factor) {
        int64_t k = 0;
        Node parameter;
        if (n.is("hp_call")) {
            require(!n[1]);
            auto fn = n[0].resolve();
            pure(fn, false);
            auto& field = graph.callee(fn);
            k = number(n[2], Type::integer);
            require(k >= 0 && k <= 4096);
            parameter = field[3];
            n = expression(field);
        }
        auto read = plain(n, "hp_widen");
        uint8_t zero = 0;
        if (read.is("hp_sub")) {
            pair(read, "hp_sub");
            zero = uint8_t(number(read[1], Type::u8));
            read = read[0];
        }
        pair(read, "hp_select");
        require(member(read[0].resolve(), body[2]) == index.source);
        auto at = read[1];
        if (parameter) {
            pair(at, "hp_add");
            require(at[1] == parameter);
            at = at[0];
        } else if (at.is("hp_add")) {
            pair(at, "hp_add");
            k = number(at[1], Type::integer);
            require(k >= 0 && k <= 4096);
            at = at[0];
        }
        auto positions = pair(at.resolve(), "hp_select");
        require(member(positions[0], body[2]) == index.starts && positions[1] == body[3]);
        if (k == 0 && !zero) {
            require(!result.radix);
            result.radix = factor;
        } else
            result.key.push_back({factor, unsigned(k), zero});
    }
    void linear(Node n, unsigned factor = 1) {
        require(++steps <= 64);
        if (n.is("hp_add")) {
            pair(n, "hp_add");
            linear(n[0], factor);
            linear(n[1], factor);
        } else if (n.is("hp_mul")) {
            pair(n, "hp_mul");
            auto scale = number(n[0], Type::integer);
            require(scale >= 1 && scale <= 1048576 / factor);
            linear(n[1], factor * unsigned(scale));
        } else
            digit(n, factor);
    }
    // Lookup of the distinct values in their source returns the first
    // occurrence of each key. The equality class of a key is unchanged
    // by remapping the accepted leading bytes to a compact ordinal.
    void prove() {
        auto take = pair(expression(body), "hp_select");
        require(take[0] == body[3]);
        auto where = take[1];
        require(where.is("hp_each") && !where[0]);
        auto match = pair(where[1], "hp_lookup");
        auto key = plain(match[1], "hp_unique");
        require(match[0] == key);
        auto selector = where[2].resolve();
        pure(selector, false);
        auto& get_index = graph.callee(selector);
        require(member(expression(get_index), get_index[3]) == "found");
        linear(key);
        require(result.radix && uint64_t(result.radix) * result.accept.size() <= 4194304);
    }
};
} // namespace
Filter selection(const ProgramGraph& graph, const Index& index, Node rule) {
    require(rule.is("hp_rule_c") && schema(rule[2]) == index.schema);
    auto& body = graph.callee(rule);
    auto [test, empty, full] = choice(body);
    pair(test, "hp_equal");
    require(test[0].integer() == 0);
    auto kept = plain(test[1], "hp_length");
    auto condition = plain(kept, "hp_where");
    unsigned budget = 0;
    auto choices = octets::predicate(condition, budget, [&](Node n) {
        auto read = pair(n, "hp_select");
        require(member(read[0], body[3]) == index.source && member(read[1], body[3]) == index.starts);
    });
    require(choices.any() && choices.count() <= 16);
    Filter filter;
    for (unsigned i = 0; i < 256; ++i)
        if (choices[i])
            filter.accept.push_back(uint8_t(i));
    auto no_rows = forms::fields(empty);
    auto some = forms::fields(full);
    require(some.size() == 3 && no_rows.size() == 3);
    for (auto& [key, n] : no_rows) {
        if (n == kept)
            filter.rows = key;
        else if (n.integer() == 0)
            filter.repeated = key;
        else {
            auto delta = pair(n, "hp_sub");
            require(member(plain(delta[0], "hp_length"), body[3]) == index.starts &&
                    plain(delta[1], "hp_length") == kept && get(some, key) == n);
            filter.filtered = key;
        }
    }
    auto rows = get(some, filter.rows);
    require(rows.is("hp_call") && rows[1] == body[3] && rows[2] == kept && !filter.filtered.empty());
    auto difference = pair(get(some, filter.repeated), "hp_sub");
    require(plain(difference[0], "hp_length") == kept && plain(difference[1], "hp_length") == rows);
    auto fn = rows[0].resolve();
    require(fn.is("hp_rule_cp") && schema(fn[4]) == index.schema && fn[2].resolve().is("hp_any"));
    Key{graph, index, graph.callee(fn), filter}.prove();
    filter.schema = {{filter.rows, {Type::integer, -1}},
                     {filter.filtered, {Type::integer, 0}},
                     {filter.repeated, {Type::integer, 0}}};
    return filter;
}
} // namespace hap::transform::loops::lines
