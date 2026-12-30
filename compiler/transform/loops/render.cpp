#include "transform/loops/groups.hpp"

namespace hap::transform::loops::groups {
namespace {
using namespace forms;
struct Report {
    Builder& emit;
    const ProgramGraph& graph;
    const Layout& layout;
    Buffer data;

    // Check each field of the combination. Folding in the original
    // order costs one pass over the small output, independent of the
    // input length. The extra row was reserved for these totals.
    void total(Node fold, const Scope& publisher) {
        auto join = step_rule(fold).resolve();
        require(!fold[0] && fold[1] == publisher[3]);
        require(join.is("hp_rule_cc") && schema(join[2]) == layout.schema &&
                schema(join[4]) == layout.schema);
        auto& combine = graph.callee(join);
        auto columns = forms::fields(expression(combine));
        require(columns.size() == layout.schema.size());
        for (auto& [key, expr] : columns) {
            auto plus = pair(expr, "hp_add");
            require(layout.schema.contains(key) && member(plus[0], combine[2]) == key &&
                    member(plus[1], combine[3]) == key);
        }
        auto i = emit.range(emit.constant(layout.groups));
        auto base = emit.mul(i, emit.constant(layout.width));
        auto j = emit.range(emit.constant(layout.width));
        auto target = emit.add(emit.constant(layout.width * layout.groups), j);
        emit.write(data, target, emit.add(emit.read(data, target), emit.read(data, emit.add(base, j))));
        emit.next();
        emit.next();
    }
    struct Render {
        Report& report;
        Builder& emit;
        const Scope& body;
        Ref id, base;
        unsigned steps = 0;
        Span field(Node n, bool vector) {
            auto key = member(n, body[3]);
            require(bool(get(report.layout.schema, key).length) == vector);
            return get(report.layout.cells, key);
        }
        Ref part(Span x, Ref i) {
            return emit.read(report.data, emit.add(emit.add(base, emit.constant(x.start)), i));
        }
        Ref first(Node perm) {
            auto span = field(plain(perm, perm.is("hp_down") ? "hp_down" : "hp_up"), true);
            auto first = emit.constant(0);
            auto index = emit.local(first);
            auto best = emit.local(part(span, first));
            auto i = emit.range(emit.constant(span.width));
            auto word = part(span, i);
            auto better = emit.cmp(perm.is("hp_down") ? Code::gt : Code::lt, word, best);
            emit.when(better);
            emit.assign(index, i);
            emit.assign(best, word);
            emit.end();
            emit.next();
            return emit.snapshot(index);
        }
        Ref value(Node n, Type t, unsigned depth = 0) {
            require(++steps <= 512 && depth < 32);
            if (t == Type::integer && n == body[2])
                return id;
            if (t == Type::integer && n.is("hp_widen"))
                return value(plain(n, "hp_widen"), Type::i64, depth + 1);
            if (t == Type::integer && n.is("hp_select")) {
                pair(n, "hp_select");
                require(n[1].integer() == 0);
                return first(n[0]);
            }
            if (t == Type::i64 && n.is("hp_fold_add")) {
                auto span = field(plain(n, "hp_fold_add"), true);
                require(span.type == t);
                auto sum = emit.local(emit.constant(0));
                auto i = emit.range(emit.constant(span.width));
                emit.assign(sum, emit.add(sum, part(span, i)));
                emit.next();
                return emit.snapshot(sum);
            }
            if (n.is("hp_add") || n.is("hp_sub")) {
                require(n.label().empty());
                auto lhs = value(n[0], t, depth + 1);
                auto rhs = value(n[1], t, depth + 1);
                return n.is("hp_add") ? emit.add(lhs, rhs) : emit.sub(lhs, rhs);
            }
            if (n.is("hp_number"))
                return emit.constant(number(n, t));
            auto slot = field(n, false);
            require(slot.type == t);
            return part(slot, emit.constant(0));
        }

        void row(TableFormat& format, Node display) {
            require(display.is("hp_join_shown"));
            format.separator = forms::text(display[4]);
            auto terms = strand(display[1]);
            auto width = unsigned(terms.size());
            format.columns = width;
            auto size = emit.constant(report.layout.groups + 1);
            auto cells = emit.space(Type::integer, (report.layout.groups + 1) * width);
            auto offset = emit.mul(id, emit.constant(width));
            for (unsigned k = 0; k < width; ++k)
                emit.write(cells, emit.add(offset, emit.constant(k)), value(terms[k], Type::integer));
            emit.next();
            emit.table(cells, size, std::move(format));
        }
    };
    void render(const Scope& printer) {
        TableFormat format{};
        auto join = expression(printer);
        if (join.is("hp_pack_bytes")) {
            join = plain(join, "hp_pack_bytes");
            format.bytes = true;
        }
        while (join.is("hp_join")) {
            pair(join, "hp_join");
            if (join[0].is("hp_text")) {
                format.prefix += forms::text(join[0]);
                join = join[1];
            } else {
                format.suffix = forms::text(join[1]) + format.suffix;
                join = join[0];
            }
            require(format.prefix.size() <= 4096 && format.suffix.size() <= 4096);
        }
        require(join.is("hp_text_join"));
        format.between = forms::text(join[1]);
        auto map = join[2];
        require(map.is("hp_each") && plain(map[0], "hp_iota").integer() == layout.groups + 1);
        auto rows = pair(map[1], "hp_join");
        require(rows[0] == printer[3]);
        total(single(rows[1]), printer);
        auto render = map[2].resolve();
        require(render.is("hp_rule_pc") && schema(render[2]) == layout.schema &&
                render[4].resolve().is("hp_any"));
        auto& display = graph.callee(render);
        auto i = emit.range(emit.constant(layout.groups + 1));
        Render write{*this, emit, display, i, emit.mul(i, emit.constant(layout.width))};
        Node result;
        if (std::ranges::any_of(display.fn->code,
                                [](auto& op) { return op.action == Action::jump_unless; })) {
            auto [test, fail, ok] = choice(display);
            require(fail.is("hp_raise"));
            pair(test, "hp_ne");
            auto lhs = write.value(test[0], Type::i64);
            auto rhs = write.value(test[1], Type::i64);
            emit.same(lhs, rhs);
            result = ok;
        } else
            result = expression(display);
        write.row(format, result);
    }
};
} // namespace
void Table::render(Node sink) {
    pure(sink, false);
    Report{emit, graph, layout, data}.render(graph.callee(sink));
}
} // namespace hap::transform::loops::groups
