#include "storage/volume.hpp"

namespace hap::rt::lib::db::local {
Index::Index(const Layout& layout, Key definition)
    : key(std::move(definition)), positions(layout.positions(key.names)) {}
std::optional<Id> Index::conflict(const Row& values, Id self) const {
    if (!key.unique)
        return {};
    auto fields = project(values, positions);
    if (missing(fields))
        return {};
    auto row = entries.find(fields);
    if (row == entries.end() || *row->second.begin() == self)
        return {};
    return *row->second.begin();
}
void Index::add(const Row& values, Id id) {
    auto fields = project(values, positions);
    auto& matches = entries[fields];
    if (key.unique && !matches.empty() && !missing(fields))
        throw Error("conflict");
    matches.insert(id);
}
void Index::erase(const Row& values, Id id) {
    auto item = entries.find(project(values, positions));
    check(item != entries.end() && item->second.erase(id) == 1, "integrityFailed");
    if (item->second.empty())
        entries.erase(item);
}
Table::Table(Layout schema) : layout(std::move(schema)) {
    layout.validate();
    for (auto& spec : layout.keys)
        indexes.try_emplace(spec.name, layout, spec);
}
const Index* Table::unique(const Strings& fields) const {
    for (auto& pair : indexes)
        if (pair.second.key.unique && pair.second.key.names == fields)
            return &pair.second;
    return nullptr;
}

Catalog::Catalog(const std::string& path, bool create) {
    if (path != ":memory:")
        file = open_volume(path, create);
}
Catalog::~Catalog() {
    release();
}
void Catalog::begin(bool write) {
    check(!broken && undo.empty() && pending.empty(), "unavailable");
    if (file)
        file->acquire(*this, write);
}
void Catalog::commit() {
    check(!broken, "unavailable");
    try {
        if (file && !pending.empty())
            file->publish(pending);
    } catch (const Error& e) {
        if (e.kind == "indeterminate")
            broken = true;
        throw;
    }
    undo.clear();
    pending.clear();
    release();
}
void Catalog::rollback(size_t position) {
    try {
        while (undo.size() > position) {
            undo.back()();
            undo.pop_back();
        }
        check(pending.size() >= position, "integrityFailed");
        pending.resize(position, Change{Edit::erase, {}});
    } catch (...) {
        broken = true;
        release();
        throw Error("rollbackFailed");
    }
}
void Catalog::release() noexcept {
    if (file)
        file->unlock();
}
void Catalog::backup(const std::string& destination) {
    check(file != nullptr, "unsupported");
    file->backup(*this, destination);
}
void Catalog::snapshot(const std::function<void(const Change&)>& emit) const {
    // Restore must see each referenced key before its child table.
    std::map<std::string, size_t> parents;
    std::map<std::string, Strings> children;
    Strings ready;
    for (auto& [name, relation] : tables) {
        const auto& refs = relation->layout.relations;
        parents[name] = refs.size();
        if (refs.empty())
            ready.push_back(name);
        for (auto& ref : refs)
            children[ref.parent].push_back(name);
    }
    for (size_t i = 0; i < ready.size(); ++i) {
        context.poll();
        auto name = ready[i];
        auto& current = table(name);
        Change create(Edit::create, name);
        create.layout = std::make_shared<Layout>(current.layout);
        emit(create);
        for (auto& [label, index] : current.indexes) {
            auto& keys = current.layout.keys;
            if (std::any_of(keys.begin(), keys.end(), [&](auto& key) { return key.name == label; }))
                continue;
            Change add(Edit::add_index, name);
            add.index = index.key;
            emit(add);
        }
        for (auto& [id, entry] : current.rows) {
            context.poll();
            Change item(Edit::store, name);
            item.id = id;
            // Encoding assigns addresses in the new volume. Keep the
            // source slot independent and release each row after encoding.
            item.entry = std::make_shared<Entry>();
            item.entry->data = read(entry);
            emit(item);
        }
        for (auto& child : children[name])
            if (!--parents.at(child))
                ready.push_back(child);
    }
    check(ready.size() == tables.size(), "integrityFailed");
}
Table& Catalog::table(const std::string& name) const {
    auto it = tables.find(name);
    check(it != tables.end(), "missingTable");
    return *it->second;
}
std::shared_ptr<const Row> Catalog::read(const Slot& entry) const {
    if (entry->data)
        return entry->data;
    check(file && entry->address, "integrityFailed");
    return file->read(*entry);
}
void Catalog::references(const Table& relation, const Row& row) const {
    for (auto& ref : relation.layout.relations) {
        auto key = project(row, relation.layout.positions(ref.fields));
        if (missing(key))
            continue;
        auto& parent = table(ref.parent);
        auto* index = parent.unique(ref.target);
        // Keep a foreign-key failure in the same conflict vocabulary
        // as a primary or secondary uniqueness violation.
        check(index && index->entries.contains(key), "conflict");
    }
}
void Catalog::verify() {
    if (file)
        file->verify();
    for (auto& [name, relation] : tables) {
        for (auto& [id, entry] : relation->rows) {
            context.poll();
            auto values = read(entry);
            references(*relation, *values);
            for (auto& pair : relation->indexes) {
                auto& index = pair.second;
                auto it = index.entries.find(project(*values, index.positions));
                check(it != index.entries.end() && it->second.contains(id), "integrityFailed");
            }
        }
    }
}
void Catalog::restrict_change(Table& parent, const Row& prior, const Row* current, size_t depth) {
    check(depth < 64, "limit");
    for (auto& [name, child] : tables) {
        for (auto& ref : child->layout.relations)
            if (ref.parent == parent.layout.name) {
                auto fields = parent.layout.positions(ref.target);
                auto key = project(prior, fields);
                if (missing(key) || (current && key == project(*current, fields)))
                    continue;
                auto columns = child->layout.positions(ref.fields);
                std::vector<Id> dependents;
                for (auto& [id, entry] : child->rows) {
                    context.poll();
                    if (project(*read(entry), columns) == key) {
                        check(!current && ref.cascade, "conflict");
                        dependents.push_back(id);
                    }
                }
                for (auto id : dependents)
                    if (child->rows.contains(id))
                        erase(*child, id, depth + 1);
            }
    }
}
void Catalog::replace(Table& relation, Id id, const Slot& entry) {
    auto it = relation.rows.find(id);
    auto next = entry ? read(entry) : nullptr;
    if (next) {
        for (auto& pair : relation.indexes)
            if (pair.second.conflict(*next, id))
                throw Error("conflict");
    }
    if (it != relation.rows.end()) {
        auto old = read(it->second);
        for (auto& pair : relation.indexes)
            pair.second.erase(*old, id);
        relation.rows.erase(it);
    }
    if (next) {
        for (auto& pair : relation.indexes)
            pair.second.add(*next, id);
        relation.rows.emplace(id, entry);
        relation.sequence = std::max(relation.sequence, id);
    }
}

void Catalog::change(Change op, bool loading) {
    std::function<void()> inverse;
    auto& name = op.name;
    switch (op.edit) {
    case Edit::create: {
        check(!tables.contains(name), "conflict");
        auto relation = std::make_shared<Table>(*op.layout);
        for (auto& ref : relation->layout.relations) {
            auto& target = table(ref.parent);
            check(target.unique(ref.target) != nullptr, "constraint");
            for (size_t i = 0; i < ref.fields.size(); ++i) {
                auto& a = relation->layout;
                auto& b = target.layout;
                check(a.columns[a.position(ref.fields[i])].type == b.columns[b.position(ref.target[i])].type,
                      "constraint");
            }
        }
        if (!loading)
            inverse = [this, name] { tables.erase(name); };
        tables.emplace(name, std::move(relation));
        break;
    }
    case Edit::drop: {
        (void)table(name);
        for (auto& pair : tables)
            for (auto& ref : pair.second->layout.relations)
                check(ref.parent != name, "constraint");
        if (!loading)
            inverse = [this, name, prior = tables.at(name)] { tables.emplace(name, prior); };
        tables.erase(name);
        break;
    }
    case Edit::add_index: {
        auto& relation = table(name);
        for (auto& pair : tables)
            check(!pair.second->indexes.contains(op.index.name), "conflict");
        Index index(relation.layout, op.index);
        for (auto& [id, entry] : relation.rows) {
            context.poll();
            index.add(*read(entry), id);
        }
        if (!loading)
            inverse = [&relation, key = op.index.name] { relation.indexes.erase(key); };
        relation.indexes.emplace(op.index.name, std::move(index));
        break;
    }
    case Edit::drop_index: {
        auto& relation = table(name);
        auto i = relation.indexes.find(op.index.name);
        check(i != relation.indexes.end() && !i->first.starts_with("#"), "missingIndex");
        if (i->second.key.unique) {
            for (auto& pair : tables)
                for (auto& ref : pair.second->layout.relations)
                    check(ref.parent != name || ref.target != i->second.key.names, "constraint");
        }
        if (!loading) {
            auto old = std::make_shared<Index>(std::move(i->second));
            inverse = [&relation, key = i->first, old] { relation.indexes.emplace(key, std::move(*old)); };
        }
        relation.indexes.erase(i);
        break;
    }
    case Edit::store:
    case Edit::erase: {
        auto& relation = table(name);
        auto item = relation.rows.find(op.id);
        check(op.id && (op.edit == Edit::store || item != relation.rows.end()), "integrityFailed");
        if (!loading) {
            auto prior = item != relation.rows.end() ? item->second : Slot{};
            inverse = [this, &relation, id = op.id, prior, seq = relation.sequence] {
                replace(relation, id, prior);
                relation.sequence = seq;
            };
        }
        replace(relation, op.id, op.entry);
        break;
    }
    }
    if (!loading) {
        try {
            undo.push_back(std::move(inverse));
            pending.push_back(std::move(op));
        } catch (...) {
            broken = true;
            throw;
        }
    }
}
void Catalog::create(Layout layout) {
    Change op(Edit::create, layout.name);
    op.layout = std::make_shared<Layout>(std::move(layout));
    change(std::move(op), false);
}
void Catalog::drop(const std::string& name) {
    change(Change{Edit::drop, name}, false);
}
void Catalog::add_index(const std::string& table_name, Key spec) {
    Change op(Edit::add_index, table_name);
    op.index = std::move(spec);
    change(std::move(op), false);
}
void Catalog::drop_index(const std::string& index) {
    for (auto& [name, relation] : tables)
        if (relation->indexes.contains(index)) {
            Change op(Edit::drop_index, name);
            op.index.name = index;
            change(std::move(op), false);
            return;
        }
    throw Error("missingIndex");
}
void Catalog::put(Table& relation, Id id, Row values) {
    relation.layout.conform(values);
    references(relation, values);
    if (auto prior = relation.rows.find(id); prior != relation.rows.end())
        restrict_change(relation, *read(prior->second), &values, 0);
    Change op(Edit::store, relation.layout.name);
    op.id = id;
    op.entry = std::make_shared<Entry>();
    op.entry->data = std::make_shared<Row>(std::move(values));
    change(std::move(op), false);
}
void Catalog::erase(Table& relation, Id id, size_t depth) {
    auto it = relation.rows.find(id);
    check(it != relation.rows.end());
    restrict_change(relation, *read(it->second), nullptr, depth);
    Change op(Edit::erase, relation.layout.name);
    op.id = id;
    change(std::move(op), false);
}
void Catalog::replay(Change operation) {
    if (operation.entry) {
        auto entry = operation.entry;
        auto row = *entry->data;
        table(operation.name).layout.conform(row);
        change(std::move(operation), true);
        entry->data.reset();
    } else
        change(std::move(operation), true);
}
} // namespace hap::rt::lib::db::local
