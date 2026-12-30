#include "transform/loops/frames.hpp"

namespace hap::transform::loops::frames {
namespace {
Layout segments(const ProgramGraph& graph, Node map, const Scope& root) {
    require(map.is("hp_each") && !map[0]);
    auto count = pair(plain(plain(map[1], "hp_iota"), "hp_floor"), "hp_div");
    require(plain(count[0], "hp_length") == root[3]);
    auto mapper = map[2].resolve();
    pure(mapper, false);
    auto& delegate = graph.callee(mapper);
    auto call = expression(delegate);
    require(call.is("hp_call") && call[1].resolve() == root[3] && call[2] == delegate[3]);
    auto pack = call[0].resolve();
    pure(pack, true);
    auto& worker = graph.callee(pack);
    auto fold = plain(expression(worker), "hp_box");
    auto step = step_rule(fold).resolve();
    require(binary(fold[0]).empty());
    pure(step, true);
    auto& item = graph.callee(step);
    auto append = pair(expression(item), "hp_join");
    auto write = append[1];
    require(append[0] == item[2] && write.is("hp_call") && !write[1]);
    Layout format{};
    format.codec = encoder(graph, write[0].resolve());
    auto bytes = pair(write[2], "hp_select");
    auto region = pair(bytes[1], "hp_range");
    require(bytes[0].resolve() == worker[2] && region[0] == item[3] &&
            add(region[1], format.codec.width) == item[3]);
    auto positions = pair(fold[1], "hp_add");
    auto n = plain(scaled(positions[1], format.codec.width), "hp_iota").integer();
    require(n && *n > 0 && *n <= 1024);
    format.blocks = unsigned(*n);
    require(scaled(positions[0], format.size()) == worker[3] && count[1].integer() == format.size());
    return format;
}
struct Writer {
    const Layout& shape;
    Builder emit;
    Buffer input, file, restored;
    Ref first = 0, total = 0;
    Ref write(Ref pos, Ref value, unsigned width) {
        for (unsigned j = 0; j < width; ++j) {
            emit.write(file, pos, emit.binary(Code::residue, value, emit.constant(256)));
            value = emit.binary(Code::quotient, value, emit.constant(256));
            pos = emit.add(pos, emit.constant(1));
        }
        emit.same(value, emit.constant(0));
        return pos;
    }
    Ref read(Ref pos, unsigned width) {
        auto x = emit.constant(0);
        while (width) {
            auto digit = emit.read(file, emit.add(pos, emit.constant(--width)));
            x = emit.add(emit.mul(x, emit.constant(256)), digit);
        }
        return x;
    }
    Ref offset(Ref i) {
        return emit.add(first, emit.mul(i, emit.constant(4)));
    }
    Ref end_of_index(Ref n) {
        return offset(emit.add(n, emit.constant(1)));
    }
    Ref encode() {
        auto count = emit.binary(Code::quotient, input.size, emit.constant(shape.size()));
        emit.check(count);
        emit.check(emit.cmp(Code::le, count, emit.constant(UINT16_MAX)));
        auto prefix = int64_t(shape.prefix.size());
        ByteSpan preamble{ByteSpan::Kind::literal};
        preamble.text = shape.prefix;
        auto at = emit.span(std::move(preamble), {}, file, emit.constant(0));
        first = write(at, count, 2);
        emit.same(first, emit.constant(prefix + 2));
        auto base = end_of_index(count);
        auto pos = emit.local(base);
        write(first, emit.constant(0), 4);
        auto i = emit.range(count);
        auto start = emit.mul(i, emit.constant(shape.size()));
        auto j = emit.range(emit.constant(shape.blocks));
        auto block = emit.add(start, emit.mul(j, emit.constant(shape.codec.width)));
        emit.assign(pos, emit.span(shape.codec.operation(), input, file, block, pos));
        emit.next();
        write(offset(emit.add(i, emit.constant(1))), emit.sub(pos, base), 4);
        emit.next();
        total = emit.snapshot(pos);
        return count;
    }
    void verify(Ref count) {
        for (unsigned j = 0; j < shape.prefix.size(); ++j)
            emit.same(emit.read(file, emit.constant(j)), emit.constant(uint8_t(shape.prefix[j])));
        auto n = read(emit.constant(int64_t(shape.prefix.size())), 2);
        emit.same(n, count);
        auto base = end_of_index(n);
        auto step = emit.range(n);
        auto next = emit.sub(n, step), id = emit.sub(next, emit.constant(1));
        auto pos = emit.local(emit.add(base, read(offset(id), 4)));
        auto stop = emit.add(base, read(offset(next), 4));
        emit.check(emit.cmp(Code::le, stop, total));
        auto j = emit.range(emit.constant(shape.blocks));
        auto at = emit.mul(j, emit.constant(shape.codec.width));
        emit.assign(pos, emit.span(shape.codec.operation(true), file, restored, pos, at));
        emit.next();
        emit.same(pos, stop);
        auto start = emit.mul(id, emit.constant(shape.size()));
        auto end = emit.add(start, emit.constant(shape.size()));
        emit.check(emit.span({ByteSpan::Kind::compare}, input, restored, start, end, emit.constant(0)));
        emit.next();
    }
    LoopPlan generate() {
        input = emit.array({3, {}}, Type::u8);
        file = emit.space(Type::u8, input.size, 2, unsigned(shape.prefix.size()) + 6);
        restored = emit.space(Type::u8, shape.size() + 31);
        auto count = encode();
        verify(count);
        emit.vector_result(file, total);
        auto plan = emit.finish();
        plan.description = "indexed run blocks with reverse recovery";
        return plan;
    }
};
} // namespace
LoopPlan stream(const ProgramGraph& graph, const Scope& root, Split nodes) {
    require(nodes.yes.is("hp_raise"));
    auto verify = plain(nodes.test, "hp_not");
    require(verify.is("hp_call") && verify[1] == root[3]);
    auto open = verify[2];
    unary(open);
    auto file = nodes.no;
    require(open[2] == file);
    unary(file);
    auto format = segments(graph, file[2], root);
    directory(graph, file[0].resolve(), open[0].resolve(), format);
    recovery(graph, verify[0].resolve(), format);
    return Writer{format, {}, {}, {}, {}}.generate();
}
} // namespace hap::transform::loops::frames
