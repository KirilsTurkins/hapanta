#include "transform/edits/domain.hpp"

namespace hap::transform::edits {
namespace {
uint64_t word(const std::string& data, size_t offset) {
    require(offset + 8 <= data.size());
    uint64_t value;
    std::memcpy(&value, data.data() + offset, 8);
    return value;
}
} // namespace
V Analysis::literal(Node n) {
    if (n.is("hp_flag"))
        return make(Kind::flag, n.op().args[0].bits != 0);
    if (auto value = n.integer()) {
        require(*value >= INT32_MIN && *value <= INT32_MAX);
        return make(Kind::number, *value);
    }
    const auto& data = n.op().args[0].text;
    if (n.is("hp_text")) {
        require(n.op().args[1].bits == 2);
        if (data.size() == 1)
            return make(Kind::byte, uint8_t(data.front()));
        require(data.empty() && !trace);
        return trace = make(Kind::trace);
    }
    require(n.is("hp_array_literal") && !data.empty() && data[0] == 1);
    if (n.label() == "u8" && data.size() == 10 && word(data, 1) == 1)
        return make(Kind::byte, uint8_t(data[9]));
    require(n.label() == "ℤ" && data.size() == 25 && word(data, 1) == 2 && word(data, 9) == 2 &&
            word(data, 17) == plan.cells && plan.cells > 0);
    return make(Kind::shape);
}

V Analysis::select(V x, V y) {
    if (is(x, Kind::raw) && is(y, Kind::row)) {
        require(stepping && fits(y->n) && y->n < plan.stride);
        return make(Kind::load, y->n);
    }
    if (is(x, Kind::buffer) && is(y, Kind::load)) {
        require(stepping);
        indices.insert(unsigned(y->n));
        return make(Kind::lookup, y->n, 0, x);
    }
    if (is(x, Kind::image) && is(y, Kind::offsets)) {
        require(y->n == plan.cells && y->d == 2);
        auto offset = y->parent ? y->parent->n : 0;
        require(offset == 0 || offset == 1);
        return make(Kind::lane, offset, 0, x->parent);
    }
    throw Decline{};
}

V Analysis::update(V index, V x, V y) {
    require(stepping && is(index, Kind::load) && is(x, Kind::buffer) && is(y, Kind::delta) &&
            y->parent->n == index->n && y->parent->parent == x && x->version.size() < 32);
    auto next = make(Kind::buffer);
    next->version = x->version;
    next->version.push_back({unsigned(index->n), unsigned(y->n), bool(y->d)});
    return next;
}

V Analysis::join(V x, V y) {
    if (is(x, Kind::low) && is(y, Kind::high) && x->parent == y->parent)
        return make(Kind::planes, 0, 0, x->parent);
    if (stepping && x == trace && is(y, Kind::byte))
        return make(Kind::append, y->n, 0, x);
    if (finished && x == trace && is(y, Kind::image) && y->parent == seed)
        return make(Kind::result, int64_t(Output::trace_words));
    if (finished && y == trace && is(x, Kind::image) && x->parent == seed)
        return make(Kind::result, int64_t(Output::words_trace));
    throw Decline{};
}

V Analysis::arithmetic(std::string_view op, V x, V y) {
    const bool add = op == "hp_add", mul = op == "hp_mul";
    if ((add || mul) && is(x, Kind::number))
        std::swap(x, y);
    if (is(x, Kind::position) && is(y, Kind::number) && (mul || add)) {
        auto n = mul ? x->n * y->n : x->n + y->n;
        auto d = mul ? x->d * y->n : x->d;
        require(fits(n) && fits(d));
        return make(Kind::position, n, d);
    }
    if (is(x, Kind::offsets) && is(y, Kind::number) && !x->parent) {
        if (mul && fits(x->d * y->n))
            return make(Kind::offsets, x->n, x->d * y->n);
        if (add)
            return make(Kind::offsets, x->n, x->d, y);
    }
    if (is(x, Kind::row) && add && is(y, Kind::number) && fits(x->n + y->n))
        return make(Kind::row, x->n + y->n);
    if (is(x, Kind::length) && add && is(y, Kind::number) && fits(x->n + y->n))
        return make(Kind::length, x->n + y->n);
    if (op == "hp_residue") {
        if (is(x, Kind::number) && x->n > 0 && is(y, Kind::length))
            return make(Kind::remainder, x->n, y->n);
        if (number(x, 256) && is(y, Kind::buffer))
            return make(Kind::low, 0, 0, y);
    }
    if (add && is(y, Kind::lookup))
        std::swap(x, y);
    if (is(x, Kind::lookup) && is(y, Kind::load) && (add || op == "hp_sub"))
        return make(Kind::delta, y->n, !add, x);
    if (mul && is(x, Kind::component) && x->n == 1 && number(y, 256))
        return make(Kind::shifted, 0, 0, x->parent);
    if (add && is(x, Kind::shifted))
        std::swap(x, y);
    if (add && is(x, Kind::component) && x->n == 0 && is(y, Kind::shifted) && x->parent == y->parent)
        return x->parent;
    throw Decline{};
}

// Normalize low/high digit planes and their inverse to one storage
// identity. Every observed packing becomes a range proof obligation.
V Analysis::layout(Node node, V x, V y) {
    if (node.is("hp_div") && is(x, Kind::buffer) && number(y, 256))
        return make(Kind::division, 0, 0, x);
    if (node.is("hp_floor") && !x && is(y, Kind::division))
        return make(Kind::high, 0, 0, y->parent);
    if (node.is("hp_reshape") && is(x, Kind::shape) && is(y, Kind::planes))
        return make(Kind::matrix, 0, 0, y->parent);
    if (node.is("hp_transpose") && !x && is(y, Kind::matrix))
        return make(Kind::columns, 0, 0, y->parent);
    if (node.is("hp_ravel") && !x && is(y, Kind::columns))
        return make(Kind::digits, 0, 0, y->parent);
    if (node.is("hp_represent") && is(x, Kind::symbol) && x->source.is("hp_form") &&
        x->source.op().args[0].text == "u8" && is(y, Kind::digits)) {
        if (stepping)
            packings.push_back(y->parent->version);
        return make(Kind::packed, 0, 0, y->parent);
    }
    if (node.is("hp_widen") && !x && is(y, Kind::lane))
        return make(Kind::component, y->n, 0, y->parent);
    throw Decline{};
}
} // namespace hap::transform::edits
