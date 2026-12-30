#include "transform/expression.hpp"
#include "ir/specialization.hpp"
#include <bit>

namespace hap::transform {
namespace statistics {
using namespace equations;
using Op = ElementOp;
using Final = ScalarFormula::Op;

template <class T> unsigned intern(std::vector<T>& list, T item) {
    auto p = std::ranges::find(list, item);
    auto i = unsigned(p - list.begin());
    if (p == list.end())
        list.push_back(std::move(item));
    return i;
}

// Row and column offsets always refer to the original input. Changing
// the leading axis affects subsequent drops, never the source storage.
struct Domain {
    unsigned rank = 0, rows = 0, columns = 0;
    bool transpose = false, flat = false;
    bool operator==(const Domain&) const = default;
    bool vector() const {
        return rank == 1 || flat;
    }
};
struct Grid {
    Domain domain;
    unsigned cell;
    bool flag = false;
};
class Analysis {
    const ProgramGraph& graph;
    Statistics s;
    unsigned budget = 0;
    std::vector<CellOp> terms;

    unsigned term(CellOp t) {
        require(++budget < 2048);
        return intern(terms, t);
    }
    unsigned plane(Input x, unsigned y) {
        return intern(s.planes, Projection{std::move(x), y});
    }
    unsigned shifted(unsigned id, unsigned y, unsigned x) {
        require(++budget < 2048);
        auto v = terms.at(id);
        if (v.op == Op::read) {
            auto slot = s.planes.at(v.a);
            v.a = plane(slot.source, slot.index + y);
            v.b += x;
        } else if (v.op == Op::previous)
            throw Decline{};
        else if (v.op >= Op::add) {
            v.a = shifted(v.a, y, x);
            if (v.op != Op::abs && v.op != Op::inverse)
                v.b = shifted(v.b, y, x);
        }
        return term(v);
    }
    unsigned comparison(std::string_view f, unsigned a, unsigned b) {
        if (f == "hp_equal" || f == "hp_ne") {
            auto eq = term({Op::equal, a, b});
            return f == "hp_equal" ? eq : term({Op::inverse, eq});
        }
        if (f == "hp_lt" || f == "hp_le")
            std::swap(a, b);
        if (f == "hp_gt" || f == "hp_lt")
            return term({Op::greater, a, b});
        require(f == "hp_ge" || f == "hp_le");
        if (terms[a].op == Op::constant && terms[a].value < INT32_MAX)
            return term({Op::greater, term({Op::constant, 0, 0, terms[a].value + 1}), b});
        if (terms[b].op == Op::constant && terms[b].value > INT32_MIN)
            return term({Op::greater, a, term({Op::constant, 0, 0, terms[b].value - 1})});
        return term({Op::inverse, term({Op::greater, b, a})});
    }
    Grid combine(std::string_view f, Grid a, Grid b) {
        auto domain = a.domain.rank ? a.domain : b.domain;
        require(domain.rank && (!a.domain.rank || !b.domain.rank || a.domain == b.domain));
        const auto x = a.cell, y = b.cell;
        if (f == "hp_and" || f == "hp_or") {
            require(a.flag && b.flag);
            return {domain, term({f == "hp_and" ? Op::both : Op::either, x, y}), true};
        }
        require(!a.flag && !b.flag);
        if (f == "hp_add" || f == "hp_sub" || f == "hp_mul" || f == "hp_min" || f == "hp_max") {
            auto op = f == "hp_add"   ? Op::add
                      : f == "hp_sub" ? Op::sub
                      : f == "hp_mul" ? Op::mul
                      : f == "hp_min" ? Op::minimum
                                      : Op::maximum;
            return {domain, term({op, x, y})};
        }
        return {domain, comparison(f, x, y), true};
    }
    Grid array(Node n, std::optional<Grid> bound = {}, unsigned depth = 0) {
        require(++budget < 2048 && depth < 64 && n);
        auto arg = [&](size_t i) { return array(n[i], bound, depth + 1); };
        if (n.id == 3 && bound)
            return *bound;
        if (n.is("hp_check")) {
            require(!bound);
            auto rank = dimensions(n[1], "i32");
            require(rank == 1 || rank == 2);
            return {{rank}, term({Op::read, plane(input(n[0]), 0)})};
        }
        if (n.is("hp_number") && n.label() == "i32")
            return {{}, term({Op::constant, 0, 0, std::bit_cast<int32_t>(uint32_t(n.op().args[0].bits))})};
        if (n.is("hp_select")) {
            auto k = n[1].integer();
            require(!bound && n.label().empty() && k && *k >= 0 && *k <= 255);
            auto src = input(checked(n[0], "i32", 1));
            const auto slot = intern(s.constants, Projection{std::move(src), unsigned(*k)});
            return {{}, term({Op::fixed, slot})};
        }
        if (n.is("hp_call")) {
            auto rule = n[0].resolve();
            require(!n[1] && !rule[1]);
            auto actual = arg(2);
            require(actual.domain.rank && !actual.flag && !actual.domain.flat);
            signature(rule, false, true,
                      [&](Node p, bool) { require(dimensions(p, "i32") == actual.domain.rank); });
            return array(expression(graph.callee(rule)), actual, depth + 1);
        }
        if (n.is("hp_transpose") || n.is("hp_ravel")) {
            require(!n[0]);
            auto g = arg(1);
            require(g.domain.rank && !g.domain.flat);
            if (n.is("hp_transpose")) {
                require(g.domain.rank == 2);
                g.domain.transpose = !g.domain.transpose;
            } else
                g.domain.flat = true;
            return g;
        }
        if (n.is("hp_drop")) {
            require(n.label().empty());
            auto d = n[0].integer();
            require(d && *d >= -64 && *d <= 64);
            auto g = arg(1);
            require(g.domain.rank && !g.domain.flat);
            const bool rows = g.domain.rank == 2 && !g.domain.transpose;
            (rows ? g.domain.rows : g.domain.columns) += unsigned(*d < 0 ? -*d : *d);
            if (*d > 0)
                g.cell = shifted(g.cell, rows ? unsigned(*d) : 0u, rows ? 0u : unsigned(*d));
            return g;
        }
        if (n.is("hp_join")) {
            auto p = n[0], tail = n[1];
            auto& data = p.op().args[0].text;
            require(p.is("hp_array_literal") && p.label() == "i32" && data.size() == 13 && data[0] == 1 &&
                    data[1] == 1 && data.find_first_not_of(char(0), 2) == data.npos && n.label().empty() &&
                    tail.is("hp_drop") && tail.label().empty() && tail[0].integer() == -1);
            auto g = array(tail[1], bound, depth + 1);
            require(g.domain == Domain{1} && terms[g.cell] == CellOp{Op::read, 0});
            s.shape.previous = true;
            g.cell = term({Op::previous});
            return g;
        }
        if (n.is("hp_abs") || n.is("hp_not")) {
            require(!n[0]);
            auto g = arg(1);
            require(g.flag == n.is("hp_not") && g.domain.rank);
            g.cell = term({g.flag ? Op::inverse : Op::abs, g.cell});
            return g;
        }
        require(n[0] && n[1] && !n[2]);
        auto a = arg(0);
        auto b = arg(1);
        return combine(n.op().target, a, b);
    }

    unsigned statistic(Node n, bool count) {
        require(n.label().empty());
        auto data = n[1];
        Grid g;
        if (!count && data.is("hp_select")) {
            require(data.label().empty());
            g = array(data[0]);
            auto mask = array(data[1]);
            require(!g.flag && mask.flag && mask.domain == g.domain);
            g.cell = term({Op::masked, g.cell, mask.cell});
        } else
            g = array(data);
        require(g.flag == count && g.domain.vector());
        if (s.totals.empty()) {
            s.shape.rank = g.domain.rank;
            s.shape.rows = g.domain.rows;
            s.shape.columns = g.domain.columns;
        }
        require(g.domain.rank == s.shape.rank && g.domain.rows == s.shape.rows &&
                g.domain.columns == s.shape.columns);
        auto slot = intern(s.totals, Statistic{g.cell, count});
        return intern(s.answer, ScalarFormula{Final::value, slot});
    }
    unsigned scalar(Node n, unsigned depth = 0) {
        require(n && ++budget < 2048 && depth < 64);
        if (n.is("hp_length") && !n[0] && n[1].is("hp_where") && !n[1][0])
            return statistic(n[1], true);
        if (n.is("hp_widen") && !n[0] && n[1].is("hp_fold_add") && !n[1][0])
            return statistic(n[1], false);
        if (n.is("hp_add") || n.is("hp_sub") || n.is("hp_mul")) {
            auto x = scalar(n[0], depth + 1);
            auto y = scalar(n[1], depth + 1);
            return intern(s.answer, ScalarFormula{n.is("hp_add")   ? Final::add
                                                  : n.is("hp_sub") ? Final::sub
                                                                   : Final::mul,
                                                  x, y});
        }
        if (auto k = n.integer()) {
            require(*k >= INT32_MIN && *k <= INT32_MAX);
            return intern(s.answer, ScalarFormula{Final::literal, 0, 0, int32_t(*k)});
        }
        auto p = input(n);
        require(!s.parameter.valid() || s.parameter == p);
        s.parameter = std::move(p);
        s.shape.parameter = true;
        return intern(s.answer, ScalarFormula{Final::parameter});
    }

    // Rebuild a shared DAG in use order. In particular a horizontal
    // shift of an expression must not leave the unshifted loads live.
    void compact() {
        std::vector<unsigned> new_ids(terms.size(), UINT32_MAX);
        auto copy = [&](auto& self, unsigned id) -> unsigned {
            auto& slot = new_ids.at(id);
            if (slot != UINT32_MAX)
                return slot;
            auto v = terms.at(id);
            if (v.op >= Op::add) {
                v.a = self(self, v.a);
                if (v.op != Op::abs && v.op != Op::inverse)
                    v.b = self(self, v.b);
            }
            slot = unsigned(s.cells.size());
            s.cells.push_back(v);
            return slot;
        };
        for (auto& t : s.totals)
            t.cell = copy(copy, t.cell);
    }

  public:
    explicit Analysis(const ProgramGraph& g) : graph(g) {}
    std::optional<Statistics> prove(const Scope& body) {
        try {
            auto& f = *body.fn;
            if (f.visible || !std::ranges::any_of(f.code, [](auto& op) {
                    return op.target == "hp_length" || op.target == "hp_fold_add";
                }))
                return {};
            auto result = expression(body);
            if (result.is("hp_fold_add") && !result[0]) {
                // Single polynomial and plain sums already have a
                // specialized schedule. Handle masked sums here.
                require(result[1].is("hp_select"));
                statistic(result, false);
            } else {
                s.shape.exact = true;
                auto last = scalar(result);
                require(last + 1 == s.answer.size());
            }
            require(!s.totals.empty());
            compact();
            s.shape.planes = unsigned(s.planes.size());
            s.shape.constants = unsigned(s.constants.size());
            if (s.valid())
                return std::move(s);
        } catch (const Decline&) {
        }
        return {};
    }
};
} // namespace statistics
void statistics_pass(ir::Program& program) {
    using namespace equations;
    ProgramGraph graph(program);
    std::vector<std::pair<Function*, Statistics>> pending;
    for (auto& f : program.functions)
        if (auto plan = statistics::Analysis(graph).prove(graph[f.symbol]))
            pending.emplace_back(&f, std::move(*plan));
    for (auto& [fn, plan] : pending) {
        auto name = fn->symbol + "$statistics";
        program.notes.push_back(
            fn->title + "  shared array reduction, " + std::to_string(plan.totals.size()) +
            (plan.totals.size() == 1 ? " observation, crop " : " observations, crop ") +
            std::to_string(plan.shape.rows) + "x" + std::to_string(plan.shape.columns) + " " + name);
        const auto left = plan.dyad() ? Arg::value(2) : Arg{};
        specialize(program, *fn, 0, {name, std::move(plan)}, left, Arg::value(3), fn->code.front().args[3]);
    }
}
} // namespace hap::transform
