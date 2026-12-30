#include "transform/loops/frames.hpp"

namespace hap::transform::loops::frames {
namespace {
void schema_check(Node resource, const Layout& format) {
    auto reader = forms::fields(resource.resolve());
    require(reader.size() == 2 && shape(get(reader, format.data)) == Column{Type::u8, -1});
    auto index = schema(get(reader, format.index));
    require(index.size() == 2 && get(index, format.offsets) == Column{Type::integer, -1} &&
            get(index, format.start) == Column{Type::integer, 0});
}
void entry(const ProgramGraph& graph, Node rule, const Layout& format) {
    require(rule.is("hp_rule_cp") && rule[2].resolve().is("hp_any"));
    schema_check(rule[4], format);
    auto& body = graph.callee(rule);
    auto [test, fail, result] = choice(body);
    require(fail.is("hp_raise"));
    auto fold = result[0];
    auto step = step_rule(fold).resolve();
    require(plain(fold[1], "hp_iota").integer() == format.blocks);
    require(step.is("hp_rule_cp") && step[2].resolve().is("hp_any"));
    auto& loop = graph.callee(step);
    auto fields = forms::fields(expression(loop));
    auto initial = forms::fields(fold[0]);
    require(fields.size() == 2 && initial.size() == 2);
    auto payload = member(result, fold);
    auto join = pair(get(fields, payload), "hp_join");
    auto call = join[1][0];
    require(call.is("hp_call") && call[1].is("hp_field") && call[1][0].resolve() == body[2] &&
            call[1].label() == format.data);
    auto decoded = decoder(graph, call[0].resolve());
    require(decoded.width == format.codec.width && member(join[1], call) == decoded.bytes &&
            member(join[0], loop[2]) == payload && binary(get(initial, payload)).empty());
    auto pos = member(call[2], loop[2]);
    require(member(get(fields, pos), call) == decoded.position);
    auto cursor = schema(step[4]);
    require(cursor.size() == 2 && get(cursor, pos) == Column{Type::integer, 0} &&
            get(cursor, payload) == Column{Type::u8, -1});
    auto address = [&](Node n) {
        pair(n, "hp_add");
        auto index = n[0][0];
        require(member(index, body[2]) == format.index && member(n[0], index) == format.start);
        auto select = pair(n[1], "hp_select");
        require(member(select[0], index) == format.offsets);
        return select[1];
    };
    require(address(get(initial, pos)) == body[3]);
    pair(test, "hp_ne");
    require(member(test[0], fold) == pos && add(address(test[1]), 1) == body[3]);
}
} // namespace
// Recovery is observable work. Check the actual decoder and its
// iteration order, then generate a reverse traversal of the published
// offsets with a fresh reconstruction of every original byte.
void recovery(const ProgramGraph& graph, Node verify, const Layout& format) {
    require(verify.is("hp_rule_pc") && verify[4].resolve().is("hp_any"));
    schema_check(verify[2], format);
    auto& body = graph.callee(verify);
    auto map = plain(expression(body), "hp_fold_and");
    require(map.is("hp_each") && !map[0]);
    auto count = pair(plain(plain(map[1], "hp_reverse"), "hp_iota"), "hp_sub");
    auto offsets = plain(count[0], "hp_length");
    require(count[1].integer() == 1 && member(offsets[0], body[3]) == format.index &&
            member(offsets, offsets[0]) == format.offsets);
    auto rule = map[2].resolve();
    pure(rule, false);
    auto& check = graph.callee(rule);
    auto same = pair(expression(check), "hp_same");
    auto source = pair(same[0], "hp_select");
    auto slice = pair(source[1], "hp_range");
    require(source[0].resolve() == body[2] && scaled(slice[0], format.size()) == check[3] &&
            add(slice[1], format.size()) == slice[0]);
    auto restore = same[1];
    require(restore.is("hp_call") && restore[1].resolve() == body[3] && restore[2] == check[3]);
    entry(graph, restore[0].resolve(), format);
}
} // namespace hap::transform::loops::frames
