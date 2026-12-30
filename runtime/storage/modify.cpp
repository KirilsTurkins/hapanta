#include "storage/scan.hpp"

namespace hap::rt::lib::db::local {
namespace {
struct Finished final : Cursor {
    int64_t count = 0;
    Rows results;
    size_t position = 0;
    bool fetch(Cells& values) override {
        if (position == results.size())
            return false;
        values = std::move(results[position++]);
        return true;
    }
    int64_t affected() const override {
        return count;
    }
};
struct Assignment {
    Positions fields;
    std::vector<Expression> expressions;

    Assignment(const Layout& schema, std::vector<Selection>& clauses, const Labels& names, const Row& params,
               bool upsert) {
        Strings columns;
        for (auto& clause : clauses) {
            clause.value.bind(names, params, upsert);
            expressions.push_back(std::move(clause.value));
            columns.push_back(clause.label);
        }
        if (!columns.empty())
            fields = schema.positions(columns);
    }
    Row apply(const Row& prior, const Row* excluded = nullptr) const {
        Row updated = prior;
        for (size_t i = 0; i < fields.size(); ++i)
            updated[fields[i]] = expressions[i].evaluate(prior, excluded);
        return updated;
    }
};
int64_t insert(Catalog& catalog, Statement& plan, const Row& params) {
    auto& relation = catalog.table(plan.name);
    auto& layout = relation.layout;
    Positions fields;
    if (plan.fields.empty()) {
        for (size_t i = 0; i < layout.columns.size(); ++i)
            fields.push_back(i);
    } else
        fields = layout.positions(plan.fields);
    const Index* conflict = nullptr;
    if (!plan.conflict.empty()) {
        conflict = relation.unique(plan.conflict);
        check(conflict != nullptr, "missingConstraint");
    }
    Assignment changes(layout, plan.assignments, labels(relation, plan.name), params, true);
    int64_t affected = 0;
    for (auto& tuple : plan.tuples) {
        context.poll();
        check(tuple.size() == fields.size(), "bindingFailed");
        Row row(layout.columns.size());
        for (size_t i = 0; i < fields.size(); ++i) {
            tuple[i].bind({}, params);
            row[fields[i]] = tuple[i].evaluate({});
        }
        layout.conform(row);
        if (conflict) {
            auto id = conflict->conflict(row);
            if (id) {
                if (changes.fields.empty())
                    continue;
                auto prior = catalog.read(relation.rows.at(*id));
                catalog.put(relation, *id, changes.apply(*prior, &row));
                ++affected;
                continue;
            }
        }
        check(relation.sequence != UINT64_MAX, "limit");
        catalog.put(relation, relation.sequence + 1, std::move(row));
        ++affected;
    }
    return affected;
}
int64_t modify(Catalog& catalog, Statement& plan, const Row& params) {
    auto& table = catalog.table(plan.name);
    auto fields = labels(table, plan.name);
    plan.filter.bind(fields, params);
    Assignment changes(table.layout, plan.assignments, fields, params, false);
    // Identify rows before changing an index used to walk them. One
    // UPDATE cannot visit a row twice even if its key changes.
    std::vector<Id> ids;
    Scan candidates(table, plan.filter, {}, 0);
    while (auto id = candidates.next()) {
        auto row = catalog.read(table.rows.at(id));
        if (plan.filter.test(*row)) {
            check(ids.size() < 1000000, "limit");
            ids.push_back(id);
        }
    }
    for (auto id : ids) {
        context.poll();
        if (plan.command == Command::remove)
            catalog.erase(table, id);
        else
            catalog.put(table, id, changes.apply(*catalog.read(table.rows.at(id))));
    }
    return static_cast<int64_t>(ids.size());
}
} // namespace
std::unique_ptr<Cursor> evaluate(Catalog& catalog, Statement plan, const Row& params) {
    check(plan.parameters == params.size(), "bindingFailed");
    if (plan.command == Command::select)
        return select(catalog, std::move(plan), params);
    auto result = std::make_unique<Finished>();
    switch (plan.command) {
    case Command::create:
        if (!plan.conditional || !catalog.tables.contains(plan.layout.name))
            catalog.create(std::move(plan.layout));
        break;
    case Command::index:
        catalog.add_index(plan.name, std::move(plan.key));
        break;
    case Command::drop_table:
        if (!plan.conditional || catalog.tables.contains(plan.name))
            catalog.drop(plan.name);
        break;
    case Command::drop_index:
        try {
            catalog.drop_index(plan.name);
        } catch (const Error& e) {
            if (e.kind != "missingIndex" || !plan.conditional)
                throw;
        }
        break;
    case Command::insert:
        result->count = insert(catalog, plan, params);
        break;
    case Command::remove:
    case Command::update:
        result->count = modify(catalog, plan, params);
        break;
    case Command::values: {
        for (size_t i = 1; i <= plan.tuples.front().size(); ++i)
            result->columns.push_back("column" + std::to_string(i));
        for (auto& tuple : plan.tuples) {
            Cells row;
            for (auto& value : tuple) {
                value.bind({}, params);
                row.push_back(hapanta(value.evaluate({})));
            }
            result->results.push_back(std::move(row));
        }
        break;
    }
    default:
        throw Error("denied");
    }
    return result;
}
} // namespace hap::rt::lib::db::local
