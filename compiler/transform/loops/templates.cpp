#include "transform/loops/lines.hpp"
#include <set>

namespace hap::transform::loops::lines {
namespace {
using namespace forms;
using Piece = Part::Kind;
struct Template {
    const ProgramGraph& graph;
    const Index& index;
    const Filter& filter;
    const Scope& publish;
    Join output;
    unsigned steps = 0;
    Node transformed;

    void footer(const Scope& body, Node n) {
        require(++steps <= 256);
        if (n.is("hp_join")) {
            pair(n, "hp_join");
            footer(body, n[0]);
            footer(body, n[1]);
            return;
        }
        auto& parts = output.footer;
        if (n.is("hp_text")) {
            parts.push_back({Piece::literal, forms::text(n)});
            return;
        }
        auto show = plain(n, "hp_show");
        if (show.is("hp_length")) {
            require(member(plain(show, "hp_length"), body[3]) == filter.rows);
            parts.push_back({Piece::count, {}});
        } else {
            auto key = member(show, body[3]);
            require(key == filter.filtered || key == filter.repeated);
            parts.push_back({key == filter.filtered ? Piece::filtered : Piece::repeated, {}});
        }
    }
    void input(Node n, std::string_view key) {
        require(n.is("hp_field") && n[0].resolve() == publish[2] && n.label() == key);
    }
    void point(Node n, Node i, std::string_view key) {
        pair(n, "hp_select");
        input(n[0], key);
        require(n[1] == i);
    }
    unsigned offset(Node n, Node i) {
        unsigned amount = 0;
        if (n.is("hp_add")) {
            pair(n, "hp_add");
            auto field = n[1].integer();
            require(field && *field >= 0 && *field <= 4096);
            amount = unsigned(*field);
            n = n[0];
        }
        point(n, i, index.starts);
        return amount;
    }
    Node mapped(Node n) {
        auto pos = pair(n, "hp_select");
        require(pos[0].is("hp_field") && pos[0].label() == output.rewrite.offsets &&
                pos[0][0].resolve() == transformed);
        return pos[1];
    }
    Part field(Node n, Node i, Column type, bool one) {
        pair(n, "hp_select");
        if (one) {
            require(type == Column{Type::u8, 0});
            input(n[0], index.source);
            return {Piece::copy, {}, offset(n[1], i), 1};
        }
        auto bounds = pair(n[1], "hp_range");
        if (n[0].is("hp_field") && n[0][0].resolve() == publish[2]) {
            input(n[0], index.source);
            auto first = offset(bounds[0], i), last = offset(bounds[1], i);
            require(last >= first && type.type == Type::u8 &&
                    (type.length == -1 || type.length == int(last - first)));
            return {Piece::copy, {}, first, last - first};
        }
        require(type == Column{Type::u8, -1} && n[0].is("hp_field"));
        auto check = n[0][0].resolve();
        require(check.is("hp_check") && check[0].is("hp_call") && !check[0][1] &&
                member(check[0][2], publish[2]) == index.source);
        if (!transformed) {
            transformed = check;
            output.rewrite = expansion(graph, check[0]);
            auto types = schema(check[1]);
            require(types.size() == 2 && get(types, output.rewrite.bytes) == Column{Type::u8, -1} &&
                    get(types, output.rewrite.offsets) == Column{Type::integer, -1});
        }
        require(n[0].label() == output.rewrite.bytes && check == transformed);
        auto start = offset(mapped(bounds[0]), i);
        point(mapped(bounds[1]), i, index.ends);
        return {Piece::expand, {}, start, 0};
    }
    struct Render {
        Template& owner;
        const Scope& body;
        Members record;
        Schema types;
        Node i;
        std::set<std::string> seen;
        void apply(Node n) {
            require(++owner.steps <= 256);
            auto& out = owner.output.body;
            if (n.is("hp_join")) {
                pair(n, "hp_join");
                apply(n[0]);
                apply(n[1]);
                return;
            }
            if (n.is("hp_text")) {
                require(n.op().args[1].bits == 2 && n.op().args[0].text.size() <= 4096);
                out.push_back({Piece::literal, n.op().args[0].text});
                return;
            }
            bool one = n.is("hp_stack");
            if (one)
                n = single(n);
            auto field_name = member(n, body[3]);
            seen.insert(field_name);
            out.push_back(owner.field(get(record, field_name), i, get(types, field_name), one));
        }
    };

    void cards(Node n) {
        auto tree = plain(n, "hp_open");
        require(tree.is("hp_join_tree") && !tree[0]);
        auto binding = tree[2];
        require(binding.is("hp_with") && !binding[0] && binding.label() == "verb");
        auto append = binding[1].resolve();
        pure(append, true);
        auto& combine = graph.callee(append);
        auto join = pair(plain(expression(combine), "hp_box"), "hp_join");
        require(plain(join[0], "hp_open") == combine[2] && plain(join[1], "hp_open") == combine[3]);
        auto map = tree[1];
        require(map.is("hp_each") && !map[0] && member(map[1], publish[3]) == filter.rows);
        auto render = map[2].resolve();
        pure(render, false);
        auto& row = graph.callee(render);
        auto call = expression(row);
        require(call.is("hp_call") && !call[1]);
        auto encode = call[0].resolve();
        require(encode.is("hp_rule_c"));
        auto& fn = graph.callee(encode);
        Render line{*this, fn, forms::fields(call[2]), schema(encode[2]), row[3], {}};
        line.apply(plain(expression(fn), "hp_box"));
        require(transformed && line.seen.size() == line.record.size() &&
                line.seen.size() == line.types.size());
    }

    Join prove() {
        auto [test, empty, full] = choice(publish);
        pair(test, "hp_equal");
        require(test[0].integer() == 0 && member(plain(test[1], "hp_length"), publish[3]) == filter.rows);
        require(empty.is("hp_call") && !empty[1] && empty[2] == publish[3]);
        auto final = empty[0].resolve();
        require(final.is("hp_rule_c") && schema(final[2]) == filter.schema);
        auto& tail = graph.callee(final);
        footer(tail, plain(expression(tail), "hp_pack_bytes"));
        pair(full, "hp_join");
        require(full[1] == empty);
        cards(full[0]);
        return std::move(output);
    }
};
} // namespace
Join pattern(const ProgramGraph& graph, const Index& index, const Filter& filter, Node rule) {
    require(rule.is("hp_rule_cc") && schema(rule[4]) == index.schema && schema(rule[2]) == filter.schema);
    return Template{graph, index, filter, graph.callee(rule), {}, 0, {}}.prove();
}
} // namespace hap::transform::loops::lines
