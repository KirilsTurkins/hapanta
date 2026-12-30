#include "storage/scan.hpp"

namespace hap::rt::lib::db::local {
namespace {
struct Bounds {
    std::map<size_t, Value> equal, start;
    size_t first;
    const Table& table;
    const Row& prior;

    void term(const Expression& condition) {
        if (condition.op == Op::conjunction) {
            for (auto& child : condition.args)
                term(child);
            return;
        }
        auto op = condition.op;
        if (op != Op::equal && op != Op::range && op != Op::greater && op != Op::at_least)
            return;
        auto& a = condition.args[0];
        auto& b = condition.args[1];
        auto column = [&](const Expression& e) {
            return e.op == Op::column && e.position >= first &&
                   e.position - first < table.layout.columns.size();
        };
        bool swap = op == Op::equal && !column(a);
        auto& field = swap ? b : a;
        auto& other = swap ? a : b;
        if (!column(field) ||
            !(other.op == Op::literal || (other.op == Op::column && other.position < first)))
            return;
        auto i = field.position - first;
        auto key = other.evaluate(prior);
        if (static_cast<size_t>(table.layout.columns[i].type) != key.index())
            return;
        (op == Op::equal ? equal : start).emplace(i, std::move(key));
    }
};
bool supports(const Index& index, size_t offset, const std::vector<Sort>& order) {
    if (offset + order.size() > index.positions.size())
        return false;
    for (size_t j = 0; j < order.size(); ++j) {
        if (order[j].descending != order[0].descending || order[j].key.op != Op::column ||
            order[j].key.position != index.positions[offset + j])
            return false;
    }
    return true;
}
} // namespace
Scan::Scan(const Table& source, const Expression& filter, const Row& prior, size_t first,
           const std::vector<Sort>& order)
    : table(source), row(source.rows.begin()) {
    Bounds bounds{{}, {}, first, table, prior};
    bounds.term(filter);
    size_t best = 0;
    for (auto& [name, candidate] : table.indexes) {
        Row key;
        const auto& parts = candidate.positions;
        for (auto column : parts) {
            auto pos = bounds.equal.find(column);
            if (pos == bounds.equal.end())
                break;
            key.push_back(pos->second);
        }
        bool complete = key.size() == parts.size();
        bool sorted =
            !order.empty() && (supports(candidate, 0, order) || supports(candidate, key.size(), order));
        bool range = !complete && bounds.start.contains(parts[key.size()]);
        size_t score = key.size() * 4 + range + 2 * sorted;
        if (complete && candidate.key.unique)
            score += 8192;
        if (score <= best)
            continue;
        best = score;
        index = &candidate;
        prefix = std::move(key);
        ordered = sorted;
    }
    if (!index)
        return;
    reverse = ordered && order[0].descending;
    auto& entries = index->entries;
    auto low = prefix;
    if (low.size() < index->positions.size()) {
        auto bound = bounds.start.find(index->positions[low.size()]);
        if (bound != bounds.start.end())
            low.push_back(bound->second);
    }
    begin = low.empty() ? entries.begin() : entries.lower_bound(low);
    if (prefix.size() == index->positions.size())
        end = entries.upper_bound(prefix);
    else if (!reverse || prefix.empty())
        end = entries.end();
    else {
        end = begin;
        while (end != entries.end() && std::equal(prefix.begin(), prefix.end(), end->first.begin())) {
            context.poll();
            ++end;
        }
    }
}
Id Scan::next() {
    context.poll();
    if (!index)
        return row == table.rows.end() ? 0 : (row++)->first;
    while (!matches || it == matches->end()) {
        if (begin == end)
            return 0;
        auto& node = *(reverse ? --end : begin++);
        if (!std::equal(prefix.begin(), prefix.end(), node.first.begin())) {
            begin = end;
            return 0;
        }
        matches = &node.second;
        it = matches->begin();
    }
    return *it++;
}
Labels labels(const Table& table, const std::string& alias) {
    Labels result;
    for (auto& item : table.layout.columns)
        result.push_back({alias, item.name});
    return result;
}
} // namespace hap::rt::lib::db::local
