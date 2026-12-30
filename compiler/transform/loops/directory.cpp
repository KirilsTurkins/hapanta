#include "transform/loops/frames.hpp"

namespace hap::transform::loops::frames {
namespace {
Node drop_byte(Node n) {
    auto div = pair(plain(n, "hp_floor"), "hp_div");
    require(div[1].integer() == 256);
    return div[0];
}
Node low_byte(Node n) {
    pair(n, "hp_residue");
    require(n[0].integer() == 256);
    return n[1];
}
// Prove a little-endian prefix count and a vector of offsets written
// low byte first. Offsets include the terminal end of the last entry.
std::string prefix(const ProgramGraph& graph, Node rule) {
    pure(rule, false);
    auto& body = graph.callee(rule);
    auto output = pair(expression(body), "hp_join");
    auto tag = binary(output[0]);
    require(!tag.empty() && tag.size() <= 128);
    auto fields = pair(output[1], "hp_join");
    auto header = strand(packed(fields[0], Type::u8));
    require(header.size() == 2);
    auto count = pair(low_byte(header[0]), "hp_sub");
    require(count[1].integer() == 1 && plain(count[0], "hp_length") == body[3] &&
            drop_byte(header[1]) == count);

    auto array = plain(plain(packed(fields[1], Type::u8), "hp_ravel"), "hp_transpose");
    pair(array, "hp_reshape");
    auto dims = strand(array[0]);
    require(dims.size() == 2 && dims[0].integer() == 4 && plain(dims[1], "hp_length") == body[3]);
    auto bytes = low_byte(array[1]);
    for (unsigned j = 0; j < 4; ++j) {
        auto word = j == 3 ? bytes : pair(bytes, "hp_join")[0];
        for (unsigned k = 0; k < j; ++k)
            word = drop_byte(word);
        require(word == body[3]);
        if (j != 3)
            bytes = bytes[1];
    }
    return tag;
}
std::string seal(const ProgramGraph& graph, Node rule) {
    pure(rule, false);
    auto& body = graph.callee(rule);
    auto file = pair(expression(body), "hp_join");
    auto tree = plain(file[1], "hp_open");
    require(tree.is("hp_join_tree") && !tree[0] && tree[1] == body[3] && tree[2].is("hp_with") &&
            !tree[2][0] && tree[2].label() == "verb");
    auto append = tree[2][1].resolve();
    pure(append, true);
    auto& fn = graph.callee(append);
    auto join = pair(plain(expression(fn), "hp_box"), "hp_join");
    require(plain(join[0], "hp_open") == fn[2] && plain(join[1], "hp_open") == fn[3]);
    auto directory = file[0];
    unary(directory);
    auto offsets = pair(directory[2], "hp_join");
    require(singleton(offsets[0], Type::integer));
    auto sizes = plain(offsets[1], "hp_scan_add");
    require(sizes.is("hp_each") && !sizes[0] && sizes[1] == body[3]);
    auto measure = sizes[2].resolve();
    pure(measure, false);
    auto& length = graph.callee(measure);
    require(plain(plain(expression(length), "hp_length"), "hp_open") == length[3]);
    return prefix(graph, directory[0].resolve());
}
Node read(Node bytes, Node n) {
    auto load = pair(plain(n, "hp_widen"), "hp_select");
    require(load[0] == bytes);
    return load[1];
}
} // namespace
void directory(const ProgramGraph& graph, Node writer, Node open, Layout& format) {
    format.prefix = seal(graph, writer);
    auto size = int64_t(format.prefix.size());
    pure(open, false);
    auto& body = graph.callee(open);
    auto [test, fail, result] = choice(body);
    require(fail.is("hp_raise"));
    auto tag = pair(test, "hp_different");
    auto take = pair(tag[0], "hp_take");
    require(take[1] == body[3] && take[0].integer() == size && binary(tag[1]) == format.prefix);
    auto outer = forms::fields(result);
    require(outer.size() == 2);
    for (auto& [key, v] : outer) {
        if (v == body[3])
            format.data = key;
        if (v.is("hp_record"))
            format.index = key;
    }
    require(!format.data.empty());
    auto inner = forms::fields(get(outer, format.index));
    require(inner.size() == 2);
    // Identify the table by its offset column. The payload must
    // immediately follow those same entries.
    for (auto& [key, v] : inner) {
        if (v.is("hp_add") && v[0].integer() == size + 2)
            format.start = key;
        else
            format.offsets = key;
    }
    auto count = add(scaled(add(get(inner, format.start), size + 2), 4), 1);
    pair(count, "hp_add");
    require(read(body[3], count[0]).integer() == size &&
            read(body[3], scaled(count[1], 256)).integer() == size + 1);
    auto n = get(inner, format.offsets);
    Node positions;
    for (int j = 0; j < 4; ++j) {
        auto address = read(body[3], j == 3 ? n : pair(n, "hp_add")[0]);
        if (!j)
            positions = address;
        else
            require(add(address, j) == positions);
        if (j != 3)
            n = scaled(n[1], 256);
    }
    require(add(plain(scaled(add(positions, size + 2), 4), "hp_iota"), 1) == count);
}
} // namespace hap::transform::loops::frames
