#include "storage/scan.hpp"

namespace hap::rt::lib::db::local {
namespace {
size_t footprint(const Row& values) {
    auto bytes = sizeof(Row) + sizeof(Value) * values.size();
    for (auto& value : values) {
        if (auto* s = std::get_if<std::string>(&value))
            bytes += s->size();
        if (auto* b = std::get_if<Blob>(&value))
            bytes += b->size();
    }
    return bytes;
}
size_t bound(Expression& expr, const Row& params) {
    expr.bind({}, params);
    auto n = number(expr.evaluate({}));
    check(n >= 0, "bindingFailed");
    return static_cast<size_t>(n);
}
struct Level {
    Table& table;
    Source& source;
    size_t base;
    bool matched = false;
    std::unique_ptr<Scan> scan;
    Level(Table& relation, Source& spec, size_t start) : table(relation), source(spec), base(start) {}
    bool advance(Catalog& catalog, Row& values) {
        while (auto id = scan->next()) {
            auto row = catalog.read(table.rows.at(id));
            std::copy(row->begin(), row->end(), values.begin() + base);
            if (!base || source.filter.test(values)) {
                matched = true;
                return true;
            }
        }
        if (!matched && source.outer) {
            std::fill_n(values.begin() + base, table.layout.columns.size(), Value{});
            matched = true;
            return true;
        }
        scan.reset();
        return false;
    }
};
struct Accumulator {
    Value value;
    int64_t count = 0;
    void add(const Expression& expression, const Row& input) {
        if (expression.op != Op::aggregate) {
            if (!count)
                value = expression.evaluate(input);
            ++count;
            return;
        }
        const auto& argument = expression.args[0];
        if (argument.op == Op::all) {
            ++count;
            return;
        }
        auto item = argument.evaluate(input);
        if (null(item))
            return;
        ++count;
        if (expression.name == "count")
            return;
        if (expression.name == "min" || expression.name == "max") {
            if (count == 1 ||
                (expression.name == "min" ? compare(item, value) < 0 : compare(item, value) > 0))
                value = std::move(item);
            return;
        }
        if (count == 1)
            value = expression.name == "avg" ? Value{0.0} : Value{int64_t{}};
        value = arithmetic(value, item, '+');
    }
    Value finish(const Expression& expression) const {
        if (expression.op != Op::aggregate)
            return count ? value : expression.evaluate({});
        if (expression.name == "count")
            return count;
        if (!count)
            return {};
        if (expression.name == "avg")
            return arithmetic(value, count, '/');
        return value;
    }
};
struct Result {
    Row data, keys;
    size_t sequence;
    size_t bytes() const {
        return sizeof(Result) + footprint(data) + footprint(keys);
    }
};

struct Query final : Cursor {
    Catalog& catalog;
    Statement plan;
    size_t skip, remaining;
    std::vector<Level> levels;
    Row values;
    bool grouped = false, sorted = false, started = false, constant = false;
    std::vector<size_t> aliases;
    std::set<Row> seen;
    size_t memory = 0, serial = 0, next = 0;
    std::vector<Result> results;

    Query(Catalog& db, Statement spec, const Row& args)
        : catalog(db), plan(std::move(spec)), skip(bound(plan.offset, args)),
          remaining(bound(plan.limit, args)) {
        Labels fields;
        std::set<std::string> sources;
        for (auto& source : plan.from) {
            check(sources.insert(source.alias).second, "ambiguousTable");
            auto& table = catalog.table(source.name);
            levels.emplace_back(table, source, fields.size());
            for (auto& field : table.layout.columns)
                fields.push_back({source.alias, field.name});
            source.filter.bind(fields, args);
        }
        values.resize(fields.size());
        plan.filter.bind(fields, args);
        grouped = !plan.group.empty();
        std::set<size_t> grouping;
        for (auto& key : plan.group) {
            key.bind(fields, args);
            check(key.op == Op::column && grouping.insert(key.position).second, "unsupported");
        }
        std::vector<Selection> projected;
        for (auto& part : plan.projection) {
            auto& value = part.value;
            if (value.op == Op::all) {
                check(!fields.empty() && part.label.empty());
                for (size_t i = 0; i < fields.size(); ++i) {
                    auto col = Expression::column(fields[i].name);
                    col.position = i;
                    projected.push_back({std::move(col), fields[i].name});
                }
                check(projected.size() <= 1024, "limit");
                continue;
            }
            if (value.op == Op::aggregate) {
                grouped = true;
                if (value.args.front().op != Op::all)
                    value.args.front().bind(fields, args);
            } else
                value.bind(fields, args);
            if (part.label.empty())
                part.label = "column" + std::to_string(projected.size() + 1);
            projected.push_back(std::move(part));
        }
        plan.projection = std::move(projected);
        for (auto& part : plan.projection) {
            auto& e = part.value;
            if (grouped && e.op != Op::aggregate && e.op != Op::literal)
                check(e.op == Op::column && grouping.contains(e.position), "groupRequired");
            columns.push_back(part.label);
        }
        for (auto& sort : plan.order) {
            auto& e = sort.key;
            size_t index = SIZE_MAX;
            if (e.op == Op::column && e.source.empty()) {
                for (size_t i = 0; i < columns.size(); ++i)
                    if (columns[i] == e.name) {
                        check(index == SIZE_MAX, "ambiguousColumn");
                        index = i;
                    }
            }
            if (index != SIZE_MAX)
                e = plan.projection[index].value;
            else {
                e.bind(fields, args);
                if (grouped) {
                    for (size_t i = 0; i < columns.size(); ++i) {
                        auto& part = plan.projection[i].value;
                        if (part.op == Op::column && e.op == Op::column && e.position == part.position) {
                            index = i;
                            break;
                        }
                    }
                    check(index != SIZE_MAX, "groupRequired");
                }
            }
            aliases.push_back(index);
        }
        sorted = plan.order.empty();
        if (!levels.empty()) {
            auto& first = levels[0];
            first.scan = std::make_unique<Scan>(first.table, plan.filter, values, 0, plan.order);
            if (levels.size() == 1 && !grouped && first.scan->ordered)
                sorted = true;
        }
    }

    bool candidate() {
        if (levels.empty()) {
            if (constant)
                return false;
            constant = true;
            return plan.filter.test(values);
        }
        size_t active = levels.size() - 1;
        while (active && !levels[active].scan)
            --active;
        while (levels[0].scan) {
            auto& level = levels[active];
            if (!level.advance(catalog, values)) {
                if (!active)
                    return false;
                --active;
            } else if (active + 1 < levels.size()) {
                auto& join = levels[++active];
                join.matched = false;
                join.scan = std::make_unique<Scan>(join.table, join.source.filter, values, join.base);
            } else if (plan.filter.test(values))
                return true;
        }
        return false;
    }
    void charge(size_t bytes) {
        check(bytes <= (64u << 20) - memory, "limit");
        memory += bytes;
    }
    bool accept(const Row& row) {
        if (!plan.distinct)
            return true;
        if (!seen.insert(row).second)
            return false;
        charge(footprint(row) + 64);
        return true;
    }
    Row project_values() const {
        Row projection;
        projection.reserve(plan.projection.size());
        for (auto& part : plan.projection)
            projection.push_back(part.value.evaluate(values));
        return projection;
    }
    bool less(const Result& a, const Result& b) const {
        for (size_t i = 0; i < a.keys.size(); ++i) {
            auto& x = a.keys[i];
            auto& y = b.keys[i];
            if (x == y)
                continue;
            auto before = null(x) || (!null(y) && compare(x, y) < 0);
            return before != plan.order[i].descending;
        }
        return a.sequence < b.sequence;
    }
    void offer(Row row) {
        if (!accept(row))
            return;
        Row keys;
        for (size_t i = 0; i < plan.order.size(); ++i)
            keys.push_back(aliases[i] == SIZE_MAX ? plan.order[i].key.evaluate(values) : row[aliases[i]]);
        Result entry{std::move(row), std::move(keys), serial++};
        // Top-k sort for ORDER BY ... LIMIT. Memory depends on the
        // requested page and offset, not the number of input rows.
        auto before = [this](const Result& a, const Result& b) { return less(a, b); };
        if (results.size() >= remaining + skip) {
            if (!less(entry, results.front()))
                return;
            std::pop_heap(results.begin(), results.end(), before);
            memory -= results.back().bytes();
            results.pop_back();
        }
        charge(entry.bytes());
        results.push_back(std::move(entry));
        std::push_heap(results.begin(), results.end(), before);
    }
    void aggregate() {
        std::map<Row, std::vector<Accumulator>> groups;
        if (plan.group.empty())
            groups[{}].resize(columns.size());
        while (candidate()) {
            Row key;
            for (auto& term : plan.group)
                key.push_back(values[term.position]);
            auto [group, fresh] = groups.try_emplace(key);
            auto& entries = group->second;
            if (fresh) {
                charge(2 * footprint(key) + columns.size() * sizeof(Accumulator) + 64);
                entries.resize(columns.size());
            }
            for (size_t i = 0; i < entries.size(); ++i)
                entries[i].add(plan.projection[i].value, values);
        }
        for (auto& pair : groups) {
            Row projected;
            for (size_t i = 0; i < columns.size(); ++i)
                projected.push_back(pair.second[i].finish(plan.projection[i].value));
            offer(std::move(projected));
        }
    }
    bool fetch(Cells& output) override {
        if (!remaining)
            return false;
        Row row;
        if (grouped || !sorted) {
            if (!started) {
                started = true;
                if (grouped)
                    aggregate();
                else
                    while (candidate())
                        offer(project_values());
                std::sort_heap(results.begin(), results.end(),
                               [this](const Result& a, const Result& b) { return less(a, b); });
                next = skip;
            }
            if (next >= results.size())
                return false;
            row = std::move(results[next++].data);
        } else {
            for (;;) {
                if (!candidate())
                    return false;
                row = project_values();
                if (!accept(row))
                    continue;
                if (!skip)
                    break;
                --skip;
            }
        }
        --remaining;
        output.clear();
        output.reserve(row.size());
        for (auto& value : row)
            output.push_back(hapanta(value));
        return true;
    }
    int64_t affected() const override {
        return 0;
    }
};
} // namespace
std::unique_ptr<Cursor> select(Catalog& db, Statement plan, const Row& params) {
    return std::make_unique<Query>(db, std::move(plan), params);
}
} // namespace hap::rt::lib::db::local
