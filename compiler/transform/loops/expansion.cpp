#include "transform/bytes.hpp"
#include "transform/loops/lines.hpp"

namespace hap::transform::loops::lines {
namespace {
// An update acts on a vector. Scalar enumeration alone would not
// justify an array guard, a constant scalar replacement or a shape
// change. Require a live, pointwise expression of the selected cells.
Node update(const ProgramGraph& graph, Node n) {
    require(n.is("hp_update_at"));
    auto call = n[2];
    require(call.is("hp_call") && !call[1]);
    auto selected = pair(call[2], "hp_select");
    require(selected[0] == n[1] && selected[1] == n[0]);
    auto rule = call[0].resolve();
    pure(rule, false);
    auto& body = graph.callee(rule);
    require(std::ranges::any_of(body.fn->code,
                                [](auto& op) { return flow::value(op, 0) == 3 || flow::value(op, 1) == 3; }));
    return expression(body);
}
std::string replacements(const ProgramGraph& graph, Node n) {
    auto expression = update(graph, n);
    for (auto& step : expression.scope->fn->code)
        if (step.action == Action::call)
            require(step.args[2].text.empty() || step.target == "hp_number");
    auto table = byte_function(*expression.scope->fn);
    require(table && table->mode == ByteMode::value && table->table.size() == 256);
    return table->table;
}
} // namespace
Rewrite expansion(const ProgramGraph& graph, Node call) {
    auto rule = call[0].resolve();
    pure(rule, false);
    auto& body = graph.callee(rule);
    auto record = forms::fields(expression(body));
    require(record.size() == 2);
    Rewrite result;
    for (auto& [key, v] : record) {
        if (v.is("hp_join"))
            result.offsets = key;
        if (v.is("hp_update_at"))
            result.bytes = key;
    }
    auto offsets = pair(forms::get(record, result.offsets), "hp_join");
    require(forms::singleton(offsets[0], Type::integer));
    auto widths = plain(offsets[1], "hp_scan_add");
    auto change = pair(update(graph, widths), "hp_add");
    require(change[0] == (*change.scope)[3] && change[1].integer() == 1);
    auto initial = pair(widths[1], "hp_repeat");
    require(plain(single(initial[0]), "hp_length") == body[3] &&
            forms::singleton(initial[1], Type::integer, 1));
    auto encoded = forms::get(record, result.bytes);
    auto prefix = replacements(graph, encoded);
    auto positions = pair(encoded[0], "hp_select");
    require(positions[0] == offsets && positions[1] == widths[0]);
    auto repeated = pair(encoded[1], "hp_repeat");
    require(repeated[0] == widths);
    unsigned budget = 0;
    auto match = [&](Node where) {
        return octets::predicate(plain(where, "hp_where"), budget, [&](Node x) { require(x == body[3]); });
    };
    auto longer = match(widths[0]);
    std::vector<std::pair<octets::Mask, std::string>> changes;
    for (auto n = repeated[1]; n != body[3]; n = n[1]) {
        require(changes.size() < 32);
        changes.emplace_back(match(n[0]), replacements(graph, n));
    }
    std::ranges::reverse(changes);
    // The exclusive positions of a positive prefix scan are unique.
    // Replacing the first item of a doubled run leaves its second item
    // intact. Consequently any slice bounded by two positions is the
    // concatenation of the expansions of the corresponding input.
    for (unsigned i = 0; i < 256; ++i) {
        unsigned x = i;
        for (auto& [mask, map] : changes)
            if (mask[i])
                x = uint8_t(map[x]);
        result.mapping.entries[i] = longer[i] ? (0x20000u | (x << 8) | uint8_t(prefix[x])) : (0x10000u | x);
    }
    return result;
}
} // namespace hap::transform::loops::lines
