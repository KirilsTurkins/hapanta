#include "transform/loops/groups.hpp"

namespace hap::transform::loops::groups {
namespace {
struct Plan {
    DigitGroups shape;
    // One sign per contribution. Zero means the source mask excluded
    // this class. All signs are proved over the entire digit domain.
    std::array<std::vector<int>, 10> signs;
};
class Analyze {
    const Builder& emit;
    const fields::Projection& projection;
    Plan plan;
    Ref key, category = 0, bin = 0, amount = 0;
    int64_t bias = -1;
    unsigned fuel = 4096;
    Ref strip(Ref id) {
        while (emit[id].op == Code::narrow32)
            id = emit[id].a;
        return id;
    }
    int64_t literal(Ref id) const {
        require(emit.literal(id));
        return emit[id].value;
    }
    Digits digits(Ref id, unsigned depth = 0) {
        require(depth < 5);
        auto v = emit[strip(id)];
        if (v.op == Code::narrow8) {
            auto sub = emit[v.a];
            require(sub.op == Code::sub);
            auto k = literal(sub.b);
            require(k >= 0 && k <= 246 && (bias < 0 || bias == k));
            bias = k;
            auto cell = emit[sub.a];
            require(cell.op == Code::read && cell.a == projection.source().base);
            if (cell.b == projection.start())
                return {0, 1};
            auto at = emit[cell.b];
            require(at.op == Code::add && at.a == projection.start());
            auto offset = literal(at.b);
            require(offset >= 0 && offset < projection.width());
            return {unsigned(offset), 1};
        }
        require(v.op == Code::add);
        auto a = strip(v.a), b = strip(v.b);
        if (emit[b].op == Code::mul)
            std::swap(a, b);
        auto times = emit[a];
        require(times.op == Code::mul);
        auto x = digits(times.a, depth + 1), y = digits(b, depth + 1);
        require(x.width + y.width <= 4 && x.first + x.width == y.first && literal(times.b) == y.radix());
        return {x.first, x.width + y.width};
    }
    bool accepts(Ref mask, int64_t value, unsigned depth = 0) {
        require(fuel-- && depth < 32);
        auto v = emit[mask];
        if (v.op == Code::literal) {
            require(v.value == 1 || v.value == 0);
            return v.value != 0;
        }
        if (v.op == Code::bit_and) {
            bool a = accepts(v.a, value, depth + 1), b = accepts(v.b, value, depth + 1);
            return a && b;
        }
        require(v.op == Code::equal || v.op == Code::ne);
        require(!category || category == v.a);
        category = v.a;
        return (value == literal(v.b)) == (v.op == Code::equal);
    }
    void prove(const Contribution& effect) {
        Ref sign = 0;
        if (effect.bin) {
            require(!bin || (effect.bin == bin && effect.target.width == plan.shape.bins));
            bin = effect.bin;
            plan.shape.bins = effect.target.width;
        }
        if (effect.target.type == Type::integer) {
            require(!effect.bin && literal(effect.amount) == 1);
        } else {
            auto term = effect.amount;
            auto delta = emit[term];
            if (delta.op == Code::choose) {
                auto negate = emit[delta.b];
                require(negate.op == Code::sub && literal(negate.a) == 0 && negate.b == delta.c);
                sign = delta.a;
                term = delta.c;
            }
            require(emit[term].op == Code::narrow32);
            auto field = emit[term].a;
            require(!amount || amount == field);
            amount = field;
        }
        for (int n = 0; n < 10; ++n) {
            bool active = accepts(effect.condition, n);
            bool negative = sign && accepts(sign, n);
            plan.signs[n].push_back(active ? (negative ? -1 : 1) : 0);
        }
    }

  public:
    Analyze(const Builder& out, const fields::Projection& input, Ref outer)
        : emit(out), projection(input), key(outer) {}
    Plan match(const fields::Row& row, const Layout& layout, const std::vector<Contribution>& effects) {
        auto& q = plan.shape;
        q.stride = projection.width();
        require(q.stride && q.stride <= 16 && effects.size() <= 16);
        q.groups = layout.groups;
        for (auto& effect : effects)
            prove(effect);
        require(amount && bin && category);
        // Every original column was evaluated eagerly. Do not lose a
        // possible conversion failure in an unrelated unused field.
        for (const auto& member : row) {
            auto id = member.second;
            require(id == key || id == category || id == bin || id == amount);
        }
        q.group = digits(key);
        q.category = digits(category);
        q.bin = digits(bin);
        auto value = emit[strip(amount)];
        if (value.op == Code::mul) {
            q.value = digits(value.a);
            q.factor = digits(value.b);
        } else
            q.value = digits(amount);
        q.bias = unsigned(bias);
        q.classes = 10;
        while (q.classes > 1 && plan.signs[q.classes - 1] == plan.signs[q.classes - 2])
            --q.classes;
        require(q.valid());
        return std::move(plan);
    }
};

// Apply masks and signs to the much smaller histogram. A row went
// to one bin, so the sum over its inner bins gives both the original
// scalar total and the original count. The low fields cannot carry.
void project(Builder& out, const Plan& plan, const std::vector<Contribution>& effects, unsigned width,
             Buffer counts, Buffer target) {
    auto& q = plan.shape;
    auto radix = out.constant(int64_t{1} << q.shift());
    auto g = out.range(out.constant(q.groups));
    auto dest = out.mul(g, out.constant(width));
    auto source = out.mul(g, out.constant(q.bins * q.classes));
    for (unsigned c = 0; c < q.classes; ++c) {
        auto& signs = plan.signs[c];
        if (std::ranges::all_of(signs, [](int sign) { return sign == 0; }))
            continue;
        auto transfer = [&](bool indexed, Ref i, Ref word) {
            for (size_t j = 0; j < effects.size(); ++j) {
                auto& effect = effects[j];
                if (!signs[j] || bool(effect.bin) != indexed)
                    continue;
                auto offset = out.add(dest, out.constant(effect.target.start));
                if (indexed)
                    offset = out.add(offset, i);
                auto count = effect.target.type == Type::integer;
                auto delta = out.binary(count ? Code::residue : Code::quotient, word, radix);
                auto old = out.read(target, offset);
                out.write(target, offset, signs[j] < 0 ? out.sub(old, delta) : out.add(old, delta));
            }
        };
        auto total = out.local(out.constant(0));
        auto base = out.add(source, out.constant(c * q.bins));
        auto i = out.range(out.constant(q.bins));
        auto word = out.read(counts, out.add(base, i));
        transfer(true, i, word);
        out.assign(total, out.add(total, word));
        out.next();
        transfer(false, 0, out.snapshot(total));
    }
    out.next();
}
} // namespace
void joint(Builder& emit, const fields::Projection& projection, const fields::Row& row, const Layout& layout,
           const std::vector<Contribution>& effects, Ref key, Ref anchor, Buffer target) {
    Plan plan;
    try {
        plan = Analyze(emit, projection, key).match(row, layout, effects);
    } catch (const Decline&) {
        return;
    }
    auto start = emit.start_prelude();
    auto counts = emit.space(Type::i64, plan.shape.cells());
    Aggregate op{Aggregate::Kind::joint};
    op.groups = plan.shape;
    emit.when(emit.observe(projection.source(), op, {}, {}, counts));
    project(emit, plan, effects, layout.width, counts, target);
    // A wide value, an out-of-domain key, a short input or a target
    // without the vector operations takes the original native loop.
    emit.otherwise();
    emit.before(anchor, start);
    emit.end();
}
} // namespace hap::transform::loops::groups
