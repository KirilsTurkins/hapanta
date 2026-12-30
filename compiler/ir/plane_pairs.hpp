#pragma once
#include "ir/statistics.hpp"

namespace hap::ir {
// Two equally indexed planes. Each path consumes the complete DAG of
// the observations it replaces. The ordinary scalar formula still
// combines the resulting totals with checked arithmetic.
struct PlanePair {
    enum class Mode { general, products, squares, selected };
    Mode mode = Mode::general;
    unsigned threshold = 0, plane = 0;
    bool reverse = false;

    explicit PlanePair(const ir::Statistics& p) {
        using enum ir::ElementOp;
        if (p.planes.size() != 2 || p.shape.rank != 1 || p.shape.previous || p.shape.columns ||
            !p.constants.empty())
            return;
        auto& cells = p.cells;
        auto product = [&](const ir::CellOp& v) {
            return v.op == mul && cells[v.a].op == read && cells[v.b].op == read &&
                   cells[v.a].a != cells[v.b].a;
        };
        bool cross = false;
        for (auto total : p.totals)
            cross |= product(cells[total.cell]);
        if (cross) {
            for (auto t : p.totals)
                if (t.count || !(product(cells[t.cell]) || cells[t.cell].op == read))
                    return;
            if (p.limit() == 32767)
                mode = Mode::products;
            return;
        }
        if (p.totals.size() != 1)
            return;
        auto test = cells[p.totals[0].cell];
        if (test.op == masked && cells[test.a].op == read) {
            auto cond = cells[test.b];
            if (cond.op == greater && cells[cond.a].op == constant && cells[cond.b].op == read &&
                cells[cond.b].a != cells[test.a].a && p.limit() == UINT32_MAX) {
                mode = Mode::selected;
                threshold = cond.a;
                plane = cells[test.a].a;
            }
            return;
        }
        if (test.op != greater || p.limit() != 32767)
            return;
        reverse = cells[test.b].op == constant;
        threshold = reverse ? test.b : test.a;
        auto sum = cells[reverse ? test.a : test.b];
        if (cells[threshold].op != constant || sum.op != add)
            return;
        auto a = cells[sum.a], b = cells[sum.b];
        auto square = [&](const ir::CellOp& v) { return v.op == mul && v.a == v.b && cells[v.a].op == read; };
        if (square(a) && square(b) && cells[a.a].a != cells[b.a].a)
            mode = Mode::squares;
    }
    StatisticsFormat format(const Statistics& p) const {
        if (mode == Mode::products)
            return StatisticsFormat::byte_products;
        if (mode == Mode::squares)
            return StatisticsFormat::word_squares;
        if (mode == Mode::selected && p.cells[threshold].value > 0 && p.cells[threshold].value <= 255)
            return StatisticsFormat::byte_selection;
        return StatisticsFormat::native;
    }
    const char* description() const {
        switch (mode) {
        case Mode::products:
            return ", paired product bounds";
        case Mode::squares:
            return ", packed sums of squares";
        case Mode::selected:
            return ", selected magnitude bound";
        default:
            return "";
        }
    }
};
} // namespace hap::ir
