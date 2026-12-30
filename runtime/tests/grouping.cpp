#include "array/keys.hpp"

#include <algorithm>
#include <array>
#include <iostream>

using namespace hap;
using namespace hap::rt;

int main() try {
    size_t tested = 0, sequences = 1;
    auto sum =
        callable([](P, P b, Site at) { return reduce(Reduction::fold, Math::add, nullptr, *b, "", at); });
    for (size_t n = 0; n <= 8; ++n, sequences *= 3) {
        for (size_t sample = 0; sample < sequences; ++sample) {
            std::vector<size_t> first, id, ordinal, counts;
            std::vector<int32_t> totals;
            std::array<int, 3> code{-1, -1, -1};
            Ints keys(n), values(n);
            auto v = sample;
            for (size_t i = 0; i < n; ++i) {
                const auto k = v % 3;
                v /= 3;
                keys[i] = static_cast<int32_t>(k);
                values[i] = static_cast<int32_t>(2 * i) - 5;
                if (code[k] == -1) {
                    code[k] = static_cast<int>(first.size());
                    first.push_back(i);
                    counts.push_back(0);
                    totals.push_back(0);
                }
                id.push_back(static_cast<size_t>(code[k]));
                ordinal.push_back(counts[id.back()]++);
                totals[id.back()] += values[i];
            }
            Shape shape{{"key", n, {}}};
            V x = stored(Kind::i32, std::move(keys), shape);
            V y = stored(Kind::i32, std::move(values), shape);
            Groups g(x);
            Groups labels(x, Groups::Detail::labels), rows(x, Groups::Detail::rows);
            if (!labels.id.empty() || !labels.counts.empty() || !labels.ordinal.empty() ||
                labels.first != first || rows.id != id || !rows.ordinal.empty() || rows.counts != counts)
                throw std::runtime_error("incorrect compact key index");
            auto sums = grouped(sum, x, y, "test");
            auto fused = group_sum(sum, g, y, "fused");
            if (g.first != first || g.id != id || g.ordinal != ordinal || g.counts != counts ||
                !identical(sums, fused) || sums.shape != vector_shape(first.size()) ||
                sums.get<Ints>() != totals)
                throw std::runtime_error("group plan differs on sequence " + std::to_string(tested));
            for (Math op : {Math::add, Math::min, Math::max, Math::land, Math::lor, Math::lxor}) {
                auto ref = callable(
                    [=](P, P b, Site at) { return reduce(Reduction::fold, op, nullptr, *b, "", at); });
                auto input = y;
                if (op == Math::land || op == Math::lor || op == Math::lxor) {
                    Flags flag(n);
                    for (size_t j = 0; j < n; ++j)
                        flag[j] = (j + sample) % 3 != 0;
                    input = stored(Kind::flag, std::move(flag), shape);
                }
                auto baseline = grouped(ref, x, input, "baseline");
                for (auto plan : {static_cast<const Groups*>(nullptr), static_cast<const Groups*>(&rows)}) {
                    auto got = aggregate(op, ref, x, plan, input, "group");
                    if (!identical(got, baseline))
                        throw std::runtime_error("inconsistent aggregate");
                }
            }
            ++tested;
        }
    }
    const double nan = std::numeric_limits<double>::quiet_NaN();
    Groups g(stored(Kind::f64, Doubles{nan, -0., -nan, 0., -0., nan}, vector_shape(6)));
    if (g.id != std::vector<size_t>{0, 1, 0, 2, 1, 0})
        throw std::runtime_error("NaN and signed zero grouping");
    std::cout << tested << " key sequences and special values passed\n";
    return tested == 9841 ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
