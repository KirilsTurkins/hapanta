#include "transform/loops/terms.hpp"

namespace hap::transform::loops {
namespace {
std::string literal_text(Node n) {
    require(n.is("hp_text") && !n.op().args[1].bits);
    auto& text = n.op().args[0].text;
    require(text.size() <= 4096 && text.find('\0') == text.npos);
    return text;
}
} // namespace
V Analysis::rows(V xs, V fn) {
    require(is(xs, Kind::indices) || is(xs, Kind::array));
    auto count = xs->ref;
    emit.check(emit.cmp(Code::gt, count, emit.constant(0)));
    auto i = emit.range(count);
    auto row = invoke(fn, {}, element(xs, i));
    require(is(row, Kind::row) && row->cells.size() && row->cells.size() <= 64);
    auto cols = unsigned(row->cells.size());
    Buffer data;
    if (emit.literal(count)) {
        auto n = emit[count].value;
        require(n > 0 && n <= 65536);
        data = emit.space(Type::integer, unsigned(n) * cols);
    } else
        data = emit.space(Type::integer, count, cols);
    auto base = emit.mul(i, emit.constant(cols));
    for (unsigned j = 0; j < cols; ++j)
        emit.write(data, emit.add(base, emit.constant(j)), row->cells[j]->ref);
    emit.next();
    ++loops;
    auto table = term(Kind::rows, count);
    table->data = data;
    table->format.columns = cols;
    table->format.separator = row->format.separator;
    return table;
}

V Analysis::table(Node n, V a, V b, V c) {
    auto op = n.op().target;
    if (op == "hp_text") {
        auto x = term(Kind::text);
        x->format.prefix = literal_text(n);
        return x;
    }
    if (op == "hp_push") {
        auto x = term(Kind::stack);
        if (a) {
            require(is(a, Kind::stack) && a->cells.size() < 64);
            x->cells = a->cells;
        }
        auto item = as_scalar(b);
        require(item->type != Type::flag && (x->cells.empty() || item->type == x->cells.front()->type));
        x->cells.push_back(item);
        return x;
    }
    if (op == "hp_stack") {
        require(is(a, Kind::stack));
        return a;
    }
    // The text pass already proved both the display map and the
    // delimiter fold. Keep the integer cells until the final sink.
    if (op == "hp_join_shown") {
        require(is(b, Kind::stack));
        auto row = term(Kind::row);
        row->cells = b->cells;
        row->format.separator = literal_text(n[4]);
        return row;
    }
    if (op == "hp_text_join") {
        require(is(b, Kind::text) && is(c, Kind::rows));
        auto result = std::make_shared<Term>(*c);
        result->kind = Kind::report;
        result->format.between = b->format.prefix;
        return result;
    }
    if (op == "hp_join" && n.label().empty()) {
        bool prefix = is(a, Kind::text);
        auto x = prefix ? b : a;
        auto y = prefix ? a : b;
        require(is(y, Kind::text) && is(x, Kind::report));
        auto out = std::make_shared<Term>(*x);
        if (prefix)
            out->format.prefix = y->format.prefix + out->format.prefix;
        else
            out->format.suffix += y->format.prefix;
        require(out->format.prefix.size() <= 4096 && out->format.suffix.size() <= 4096);
        return out;
    }
    if (op == "hp_pack_bytes" && !a && is(b, Kind::report)) {
        auto result = std::make_shared<Term>(*b);
        result->kind = Kind::bytes;
        result->format.bytes = true;
        return result;
    }
    throw Decline{};
}
} // namespace hap::transform::loops
