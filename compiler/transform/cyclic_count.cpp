#include "ir/specialization.hpp"
#include "transform/flow.hpp"
#include <set>

namespace hap::transform {
namespace {
using namespace flow;

// An affine Boolean map on a ring of cells. Equal translations cancel,
// and composing maps convolves their coefficients modulo two. Ignore
// the common translation only after composing with all its siblings.
struct Parity {
    std::set<int64_t> taps;
    bool invert = false;
    void toggle(int64_t d) {
        auto [i, added] = taps.insert(d);
        if (!added)
            taps.erase(i);
    }
    bool odd() const {
        return taps.size() % 2 != 0;
    }
};

std::optional<Parity> compose(const Parity& outer, const Parity& inner) {
    Parity result;
    result.invert = outer.invert != (outer.odd() && inner.invert);
    if (&outer == &inner) {
        // Cross terms occur twice, even when two offsets differ by
        // a multiple of the as-yet unknown ring length.
        for (auto a : outer.taps)
            result.toggle(a * 2);
    } else {
        for (auto a : outer.taps)
            for (auto b : inner.taps)
                result.toggle(a + b);
    }
    if (result.taps.size() > 64)
        return {};
    return result;
}

std::optional<Parity> power(Parity step, uint64_t count) {
    Parity result{{0}};
    while (count) {
        if (count & 1) {
            auto next = compose(result, step);
            if (!next)
                return {};
            result = std::move(*next);
        }
        count >>= 1;
        if (count)
            step = *compose(step, step);
    }
    return result;
}

std::optional<Parity> analyze(const Body& body) {
    if (!body.complete || body.fn.parameters != Function::Parameters::unary || body.fn.code.size() > 128)
        return {};
    std::map<Id, Parity> maps{{3, Parity{{0}}}};
    for (const auto& op : body.fn.code) {
        if (op.action == Action::finish)
            break;
        if (op.target == "hp_number")
            continue;
        auto get = [&](size_t i) -> const Parity* {
            const auto arg = body[value(op, i)];
            if (arg.scope != &body)
                return nullptr;
            auto p = maps.find(arg.id);
            return p == maps.end() ? nullptr : &p->second;
        };
        auto right = get(1);
        if (!right || op.args[2].kind != Arg::Kind::null)
            return {};
        auto& next = maps[op.result];
        if (op.target == "hp_rotate") {
            auto shift = integer(body[value(op, 0)].op());
            if (!shift || *shift < INT32_MIN || *shift > INT32_MAX)
                return {};
            for (auto t : right->taps)
                next.toggle(t + *shift);
            next.invert = right->invert;
        } else if (op.target == "hp_not") {
            next = *right;
            next.invert = !next.invert;
        } else if (op.target == "hp_xor" || op.target == "hp_equal" || op.target == "hp_ne") {
            auto left = get(0);
            if (!left)
                return {};
            next = *left;
            for (auto t : right->taps)
                next.toggle(t);
            next.invert = (left->invert != right->invert) != (op.target == "hp_equal");
        } else
            return {};
        if (next.taps.size() > 64)
            return {};
    }
    if (auto it = maps.find(body.result().id); it != maps.end())
        return it->second;
    return {};
}

void recognize(Program& program, Function& f, const Bodies& bodies) {
    Body root(f);
    const auto length = root.result();
    if (!length.is("hp_length") || !length[1].is("hp_where") || length[1][0])
        return;
    auto it = length[1][1];
    if (!it.is("hp_iterate") || !it[0].is("hp_rule_p") || it[0][1] || !it[0][2].is("hp_any"))
        return;
    // At most 128 signed 32-bit translations per source body and at
    // most 2^24 iterations keep every symbolic offset inside int64_t.
    auto count = integer(it[2].op());
    if (!count || *count <= 0 || *count > (1 << 24))
        return;
    auto step = analyze(Body(*bodies.at(it[0].op().args[0].text)));
    if (!step)
        return;
    auto map = power(*step, *count);
    if (!map)
        return;
    CyclicCount plan;
    plan.complement = map->invert;
    for (auto tap : map->taps) {
        const auto d = tap - *map->taps.begin();
        if (d > 4096)
            return;
        plan.offsets.push_back(unsigned(d));
    }

    auto source = it[1];
    if (source.is("hp_ne") || source.is("hp_equal")) {
        for (auto side : {0, 1}) {
            auto constant = source[side];
            if (constant.is("hp_number") && constant.op().args[2].text == "i32") {
                plan.words = true;
                plan.equal = uint32_t(constant.op().args[0].bits);
                if (source.is("hp_ne") && map->odd())
                    plan.complement = !plan.complement;
                source = source[1 - side];
                break;
            }
        }
    }
    if (!source || !plan.valid())
        return;
    // Keep all setup and form checks in source order. The only work
    // the successful call may bypass is the proved suffix.
    size_t pos = f.code.size() - 1;
    while (pos) {
        auto& op = f.code[pos - 1];
        if (op.result != length.id && op.result != length[1].id && op.result != it.id &&
            (!plan.words || op.result != it[1].id) && op.result != it[2].id)
            break;
        --pos;
    }
    const auto& start = f.code[pos];
    if (&start > &it.op())
        return;
    const auto name = f.symbol + "$parity";
    program.notes.push_back(f.title + "  cyclic parity " + std::to_string(*count) + " steps, " +
                            std::to_string(plan.offsets.size()) + " translations " + name);
    specialize(program, f, pos, {name, plan}, {}, Arg::value(source.id), it.op().args[3]);
}
} // namespace
void cyclic_counts(ir::Program& program) {
    Bodies bodies;
    for (auto& f : program.functions)
        bodies.emplace(f.symbol, &f);
    for (auto& f : program.functions)
        if (f.code.size() <= 256 && !f.visible &&
            std::ranges::any_of(f.code, [](auto& op) { return op.target == "hp_iterate"; }))
            recognize(program, f, bodies);
}
} // namespace hap::transform
