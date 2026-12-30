#include "standard/storage/schema.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::db {
// One immutable descriptor per pool, protected by Access. A weak owner and
// the record's write revision guard against address reuse and in-place edits.
// Neither database contents nor the result of checked() are ever cached.
struct TableBinding {
    std::weak_ptr<Storage> owner;
    uint32_t revision;
    Definition table;

    explicit TableBinding(const V& data)
        : owner(data.payload), revision(data.payload->record_revision()), table(data) {}

    bool matches(const V& data) const {
        return revision != UINT32_MAX && owner.lock() == data.payload &&
               revision == data.payload->record_revision();
    }

    V entity(const V& key) const {
        // The public key follows the nested record. The on-disk composite
        // key is indexed by the full selector string for each leaf.
        auto id = table.key.size() == 1 ? key : table.key_of(key);
        table.validate_key(id);
        return id;
    }
};
namespace {
std::shared_ptr<const TableBinding> binding(Access& access, const V& spec) {
    auto data = unbox(field(spec, "table"));
    require(data.scalar() && data.kind == Kind::record && !data.form && data.payload,
            "expected one table description");
    auto& last = access.pool().last_table;
    if (!last || !last->matches(data))
        last = std::make_shared<TableBinding>(data);
    return last;
}

void require_table(Access& access, bool reading = false) {
    if (!reading || access.port->role != Role::reader)
        access.require_role({Role::database, Role::transaction});
    if (access.pool().consume("incompatibleSchema"))
        throw Error("incompatibleSchema");
}
std::string markers(size_t n) {
    std::string sql;
    for (size_t i = 0; i < n; ++i)
        sql += i ? ",?" : "?";
    return sql;
}
void append_fields(Cells& params, const Definition& d, const V& value) {
    for (auto& k : d.columns)
        params.push_back(text(ordered_key(selected(value, k))));
}
void touched(Engine& e) {
    e.execute("UPDATE hap_meta SET epoch=epoch+1 WHERE id=1");
}
V find(Access& access, const V& spec) {
    require_table(access, true);
    auto bound = binding(access, spec);
    auto& table = bound->table;
    auto key = bound->entity(field(spec, "key"));
    auto& e = access.db();
    auto rows = e.query("SELECT payload FROM " + checked(e, table) + " WHERE entity=?", {text(pack(key))}, 1);
    access.pool().trace("find", text(table.name));
    if (rows.empty())
        return outcome("missing");
    auto data = unpack(string(rows[0][0]));
    table.validate_row(data);
    return tag("found", data);
}
V update(Access& access, const V& spec) {
    const bool remove = !has(spec, "value");
    require_table(access);
    auto bound = binding(access, spec);
    auto& table = bound->table;
    auto key = bound->entity(field(spec, "key")), expected = field(spec, "expected");
    auto path = string(field(spec, "path"));
    const auto id = text(pack(key));
    auto& e = access.db();
    Transaction tx(e);
    auto name = checked(e, table);
    auto rows = e.query("SELECT payload FROM " + name + " WHERE entity=?" + (e.shared() ? " FOR UPDATE" : ""),
                        {id}, 1);
    if (rows.empty() || !identical(selected(unpack(string(rows[0][0])), path), expected)) {
        access.pool().trace("unchanged", text(table.name));
        return tag("changed", flag(false));
    }
    if (remove) {
        e.execute("DELETE FROM " + name + " WHERE entity=?", {id});
        e.execute(
            "INSERT INTO hap_versions VALUES(?,?,?) ON CONFLICT(name,entity) DO UPDATE SET revision=excluded.revision",
            {text(table.name), id, text(pack(record({{"path", text(path)}, {"value", expected}})))});
    } else {
        const auto value = field(spec, "value");
        table.validate_row(value);
        if (!identical(key, table.key_of(value)))
            throw Error("keyChanged");
        auto next = selected(value, path);
        if (!at_most(expected, next) || identical(expected, next))
            throw Error("invalidRevision");
        std::string sql = "UPDATE " + name + " SET payload=?";
        for (size_t i = 0; i < table.columns.size(); ++i)
            sql += ",c" + std::to_string(i) + "=?";
        Cells params{text(pack(value))};
        append_fields(params, table, value);
        params.push_back(id);
        e.execute(sql + " WHERE entity=?", params);
    }
    touched(e);
    tx.commit();
    access.pool().trace(remove ? "removed" : "replaced", text(table.name));
    return tag("changed", flag(true));
}
struct Bookmark final : Opaque {
    std::weak_ptr<Pool> pool;
    std::string identity;
    int64_t epoch = 0;
    Cells positions;
};
struct Ordering {
    std::string column;
    bool desc;
};
V select(Access& access, const V& spec) {
    require_table(access, true);
    auto bound = binding(access, spec);
    auto& d = bound->table;
    auto page = field(spec, "page");
    auto size = count(field(page, "size"));
    require(size > 0 && size <= 1000, "invalid page bound");
    auto& e = access.db();
    Transaction tx(e);
    auto name = checked(e, d);
    auto version = current(e).identity;
    const auto epoch = index(e.query("SELECT epoch FROM hap_meta WHERE id=1").at(0).at(0));
    std::string where = " WHERE 1=1";
    Cells params;
    auto conditions = field(spec, "where");
    for (auto& clause : sequence(conditions)) {
        if (clause.kind == Kind::unit)
            continue;
        auto path = selector(field(clause, "field"));
        auto col = d.column(path);
        auto bind = [&](const V& v) {
            require(identical(selected(d.row, path), describe_value(v)),
                    "predicate value has the wrong form");
            params.push_back(text(ordered_key(v)));
        };
        if (has(clause, "equal")) {
            where += " AND " + col + "=?";
            bind(field(clause, "equal"));
        } else {
            where += " AND " + col + " BETWEEN ? AND ?";
            bind(field(clause, "low"));
            bind(field(clause, "high"));
        }
    }
    std::vector<Ordering> order;
    auto rules = field(spec, "order");
    require(rules.size() && rules.size() <= 16, "invalid sort fields");
    order.reserve(rules.size());
    for (auto& rule : items(rules))
        order.push_back({d.column(string(field(rule, "path"))), truth(field(rule, "descending"))});
    std::string projection = "SELECT payload", sort;
    for (auto& term : order) {
        projection += "," + term.column;
        sort += (sort.empty() ? " ORDER BY " : ",") + term.column + (term.desc ? " DESC" : " ASC");
    }
    auto identity = digest(version + name + where + sort + pack(list(params)));
    auto after = field(page, "after");
    if (after.kind != Kind::unit) {
        auto cursor = after.kind == Kind::opaque && after.scalar() && !after.form
                          ? std::dynamic_pointer_cast<Bookmark>(after.get<Resource>())
                          : nullptr;
        if (!cursor || cursor->pool.lock() != access.port->pool || cursor->identity != identity)
            return outcome("invalidCursor");
        if (cursor->epoch != epoch)
            return outcome("staleCursor");
        where += " AND (";
        for (size_t i = 0; i < order.size(); ++i) {
            where += i ? " OR (" : "(";
            for (size_t j = 0; j < i; ++j) {
                where += order[j].column + "=? AND ";
                params.push_back(cursor->positions[j]);
            }
            where += order[i].column + (order[i].desc ? "<?)" : ">?)");
            params.push_back(cursor->positions[i]);
        }
        where += ")";
    }
    params.push_back(natural(size + 1));
    auto data = e.query(projection + " FROM " + name + where + sort + " LIMIT ?", params, size + 1);
    V next = outcome("end");
    if (data.size() > size) {
        auto cursor = std::make_shared<Bookmark>();
        cursor->pool = access.port->pool;
        cursor->identity = std::move(identity);
        cursor->epoch = epoch;
        auto& last = data[size - 1];
        cursor->positions.assign(last.begin() + 1, last.end());
        next = tag("after", resource(cursor));
        data.pop_back();
    }
    Cells values;
    for (auto& row : data) {
        auto value = unpack(string(row.front()));
        d.validate_row(value);
        values.push_back(std::move(value));
    }
    tx.commit();
    access.pool().trace("select", natural(data.size()));
    auto rows = stored(Kind::record, std::move(values), vector_shape(data.size()), d.row);
    return tag("selected", record({{"rows", rows}, {"next", next}}));
}
} // namespace
bool insert(Engine& e, const Definition& d, const V& value) {
    d.validate_row(value);
    Transaction tx(e);
    auto name = checked(e, d);
    auto id = text(pack(d.key_of(value)));
    auto removed = e.query("SELECT revision FROM hap_versions WHERE name=? AND entity=?", {text(d.name), id});
    if (!removed.empty()) {
        auto tombstone = unpack(string(removed[0][0]));
        auto before = field(tombstone, "value");
        auto now = selected(value, string(field(tombstone, "path")));
        if (!at_most(before, now) || identical(before, now))
            throw Error("invalidRevision");
    }
    Cells params{id, text(pack(value))};
    append_fields(params, d, value);
    try {
        e.execute("INSERT INTO " + name + " VALUES(" + markers(params.size()) + ")", params);
    } catch (const Error& error) {
        if (error.kind == "conflict")
            return false;
        throw;
    }
    touched(e);
    tx.commit();
    return true;
}
} // namespace hap::rt::lib::db
namespace hap::rt::lib {
HAP_STD(storage,Lookup) {
    return db::guarded([&] {
        db::Access access(a);
        return db::find(access, b);
    });
}
HAP_STD(storage,Scan) {
    return db::guarded([&] {
        db::Access access(a);
        return db::select(access, b);
    });
}
HAP_STD(storage,Create) {
    return db::guarded([&] {
        db::Access access(a);
        db::require_table(access);
        auto bound = db::binding(access, b);
        bool saved = db::insert(access.db(), bound->table, field(b, "value"));
        access.pool().trace(saved ? "insert" : "conflict", text(bound->table.name));
        return tag("created", flag(saved));
    });
}
HAP_STD(storage,Change) {
    return db::guarded([&] {
        db::Access access(a);
        return db::update(access, b);
    });
}
} // namespace hap::rt::lib
