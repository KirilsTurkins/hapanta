#include "transform/loops/forms.hpp"
#include "transform/loops/terms.hpp"

namespace hap::transform::loops {
namespace {
using namespace forms;
// Verify the grid calculus independently from the producer of the
// input record and the shape of the surrounding map.
struct Blocks {
    const ProgramGraph& graph;
    std::string source, width, height;
    uint8_t ink = 0;
    unsigned taps = 0;
    void term_at(Node vertex, Node at, Node cells, Node pitch, unsigned depth = 0) {
        require(depth <= 4);
        if (vertex.is("hp_add")) {
            pair(vertex, "hp_add");
            term_at(vertex[0], at, cells, pitch, depth + 1);
            term_at(vertex[1], at, cells, pitch, depth + 1);
            return;
        }
        pair(vertex, "hp_select");
        require(vertex[0] == cells);
        auto index = vertex[1];
        unsigned tap = 0;
        if (index != at) {
            pair(index, "hp_add");
            require(index[0] == at);
            auto delta = index[1];
            if (delta == pitch)
                tap = 2;
            else if (delta.integer() == 1)
                tap = 1;
            else {
                pair(delta, "hp_add");
                require(delta[0].integer() == 1 && delta[1] == pitch);
                tap = 3;
            }
        }
        require(!(taps & (1u << tap)));
        taps |= 1u << tap;
    }
    void prepare(Node producer, Node consumer) {
        auto& transform = graph.callee(consumer);
        auto reshape = pair(expression(transform), "hp_reshape");
        auto dimensions = strand(reshape[0]);
        require(dimensions.size() == 2);
        auto high = member(dimensions[0], transform[3]), wide = member(dimensions[1], transform[3]);
        auto update = reshape[1];
        require(update.is("hp_update_at"));
        auto positions = update[0];
        auto fill = pair(update[1], "hp_repeat");
        auto mask = plain(positions, "hp_where");
        require(singleton(fill[1], Type::u8) && plain(single(fill[0]), "hp_length") == mask);
        auto set = update[2];
        require(set.is("hp_call") && !set[1]);
        auto view = pair(set[2], "hp_select");
        require(view[0] == fill && view[1] == positions);
        pure(set[0], false);
        auto& action = graph.callee(set[0]);
        auto plus = pair(expression(action), "hp_add");
        require(plus[1] == action[3]);
        ink = uint8_t(number(plus[0], Type::u8));

        pair(mask, "hp_ge");
        auto column = member(plain(mask[0], "hp_widen"), transform[3]);
        auto quotient = pair(plain(mask[1], "hp_ceil"), "hp_div");
        auto sum = plain(plain(quotient[0], "hp_widen"), "hp_fold_add");
        require(member(sum, transform[3]) == column &&
                member(plain(quotient[1], "hp_length"), transform[3]) == column);
        require(consumer.is("hp_rule_c"));
        auto types = schema(consumer[2]);
        require(wide != high && types.size() == 3 && get(types, high) == Column{Type::integer, 0} &&
                get(types, wide) == Column{Type::integer, 0} && get(types, column) == Column{Type::i32, -1});

        auto& reduce = graph.callee(producer);
        auto record = forms::fields(expression(reduce));
        require(record.size() == 3);
        auto halves = [&](Node n) {
            auto ratio = pair(plain(n, "hp_floor"), "hp_div");
            require(ratio[1].integer() == 2);
            return ratio[0];
        };
        auto w = get(record, wide), h = get(record, high);
        auto pitch = halves(w);
        width = member(pitch, reduce[3]);
        height = member(halves(h), reduce[3]);
        auto total = get(record, column);
        Node first = total;
        for (unsigned j = 0; j < 4 && first.is("hp_add"); ++j)
            first = first[0];
        pair(first, "hp_select");
        source = member(packed(first[0], Type::i32), reduce[3]);
        auto at = first[1];
        auto outer = plain(at, "hp_ravel");
        require(outer.is("hp_outer"));
        auto plus_fn = outer[2];
        require(plus_fn.is("hp_function") && plus_fn[2].is("hp_with") && plus_fn[2].label() == "left" &&
                !plus_fn[2][0] && plus_fn[2][1].is("hp_any"));
        auto& add = graph.callee(plus_fn);
        auto plus_index = pair(expression(add), "hp_add");
        require(plus_index[0] == add[2] && plus_index[1] == add[3]);
        auto y = pair(outer[0], "hp_mul");
        auto x = pair(outer[1], "hp_mul");
        auto rows = pair(y[0], "hp_mul");
        require(rows[0].integer() == 2 && rows[1] == pitch && plain(y[1], "hp_iota") == h &&
                x[0].integer() == 2 && plain(x[1], "hp_iota") == w);
        term_at(total, at, first[0], pitch);
        require(taps == 15);
    }
};
} // namespace
V Analysis::tile_map(V grid, V function) {
    require(is(grid, Kind::grid) && is(function, Kind::verb) && function->source.is("hp_rule_p"));
    auto& worker = graph.callee(function->source);
    auto last = expression(worker);
    require(last.is("hp_call") && !last[1] && last[2].is("hp_call") && !last[2][1]);
    auto reduce = last[2][0].resolve(), mask = last[0].resolve();
    Blocks blocks{graph, {}, {}, {}};
    blocks.prepare(reduce, mask);
    auto frame = last[2][2];
    require(frame.is("hp_call"));
    auto zero = emit.constant(0);
    auto tile_width = emit.local(zero), tile_height = emit.local(zero);
    auto i = emit.range(grid->ref);
    auto record = body(worker, function->x, {}, scalar(i), {}, function, frame);
    require(is(record, Kind::record));
    signature(reduce, V{}, record, [&](Node pattern, V value) { expect(pattern, value); });
    auto width = record->field(blocks.width);
    auto height = record->field(blocks.height);
    auto pixels = record->field(blocks.source);
    require(is(width, Kind::scalar) && width->type == Type::integer && is(height, Kind::scalar) &&
            height->type == Type::integer && is(pixels, Kind::array) && pixels->type == Type::u8 &&
            !pixels->x && pixels->stride == 1 && !pixels->offset && pixels->data.type == Type::u8);
    auto w = width->ref, h = height->ref;
    emit.check(emit.cmp(Code::ge, w, emit.constant(2)));
    emit.check(emit.cmp(Code::ge, h, emit.constant(2)));
    emit.same(emit.mul(w, h), pixels->ref);
    auto cols = grid->cells[1]->ref;
    auto half_width = emit.binary(Code::quotient, w, emit.constant(2));
    auto half_height = emit.binary(Code::quotient, h, emit.constant(2));
    emit.when(emit.cmp(Code::equal, i, zero));
    emit.assign(tile_width, half_width);
    emit.assign(tile_height, half_height);
    emit.otherwise();
    emit.same(tile_width, half_width);
    emit.same(tile_height, half_height);
    emit.end();
    auto pitch = emit.mul(tile_width, cols);
    auto row = emit.mul(emit.binary(Code::quotient, i, cols), tile_height);
    auto col = emit.mul(emit.binary(Code::residue, i, cols), tile_width);
    auto offset = emit.add(emit.mul(row, pitch), col);
    auto target = emit.space(Type::u8, pixels->data.size, 1, 0, 4);
    auto geometry = emit.space(Type::integer, 5);
    unsigned k = 0;
    for (auto argument : {pixels->begin ? pixels->begin : zero, w, h, offset, pitch})
        emit.write(geometry, emit.constant(k++), argument);
    Aggregate q{Aggregate::Kind::block_mean};
    q.bias = blocks.ink;
    emit.observe(pixels->data, q, target, geometry);
    emit.next();
    ++loops;
    auto out = term(Kind::tiles, emit.mul(grid->ref, emit.mul(tile_width, tile_height)), Type::u8);
    out->data = target;
    return out;
}
V Analysis::tile(Node n, V a, V b, V c) {
    if (n.is("hp_array_literal") && n.label() == "ℤ") {
        auto& raw = n.op().args[0].text;
        require(raw.size() >= 17 && raw[0] == 1);
        uint64_t count;
        std::memcpy(&count, raw.data() + 1, 8);
        require(count <= 64 && raw.size() == 9 + 8 * count);
        auto result = term(Kind::constants);
        for (unsigned j = 0; j < count; ++j) {
            int64_t x;
            std::memcpy(&x, raw.data() + 9 + 8 * j, 8);
            result->cells.push_back(scalar(emit.constant(x)));
        }
        return result;
    }
    if (n.is("hp_reshape") && n.label().empty() && is(a, Kind::constants) && is(b, Kind::indices)) {
        require(a->cells.size() == 2 && b->stride == 1 && !b->offset);
        auto result = term(Kind::grid, b->ref);
        int64_t size = 1;
        for (auto& dimension : a->cells) {
            auto x = emit[dimension->ref].value;
            require(x > 0 && x <= 256);
            size *= x;
        }
        require(emit.literal(b->ref) && emit[b->ref].value == size);
        result->cells = a->cells;
        return result;
    }
    if (n.is("hp_rank") && !a && is(c, Kind::record)) {
        require(c->fields.size() == 3);
        for (auto name : {"left", "right"}) {
            auto k = c->field(name);
            require(is(k, Kind::scalar) && k->type == Type::integer && emit.literal(k->ref) &&
                    !emit[k->ref].value);
        }
        return tile_map(b, c->field("verb"));
    }
    if (n.is("hp_permute") && is(a, Kind::constants) && is(b, Kind::tiles)) {
        require(a->cells.size() == 4);
        unsigned i = 0;
        for (int axis : {0, 2, 1, 3})
            require(emit[a->cells[i++]->ref].value == axis);
        auto permuted = std::make_shared<Term>(*b);
        permuted->kind = Kind::raster;
        return permuted;
    }
    if (n.is("hp_ravel") && !a && n.label().empty() && is(b, Kind::raster)) {
        auto flat = array(b->data);
        flat->ref = b->ref;
        return flat;
    }
    throw Decline{};
}
} // namespace hap::transform::loops
