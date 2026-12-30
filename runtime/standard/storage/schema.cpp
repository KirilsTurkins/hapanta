#include "standard/storage/schema.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::db {
namespace {
bool ordered(const V& type) {
    auto k = type.kind;
    return type.scalar() && (fixed(k) || k == Kind::integer || k == Kind::text || k == Kind::character ||
                             k == Kind::flag || floating(k));
}
Strings selectors(const V& fields) {
    std::set<std::string> seen;
    Strings names;
    for (auto& path : sequence(fields)) {
        auto name = selector(path);
        require(seen.insert(name).second, "duplicate field in key");
        names.push_back(name);
    }
    require(!names.empty() && names.size() <= 16, "expected one through sixteen key fields");
    return names;
}
std::string joined(const Strings& fields) {
    std::string out;
    for (auto& k : fields)
        out += "|" + std::to_string(k.size()) + ":" + k;
    return out;
}
void columns(const V& row, std::string prefix, Strings& out) {
    for (auto& [k, x] : row.get<Fields>()) {
        if (ordered(x))
            out.push_back(prefix + k);
        else if (x.kind == Kind::record && x.scalar())
            columns(x, prefix + k + ".", out);
        require(x.form && x.kind != Kind::any && x.kind <= Kind::alternative, "unsupported persistent form");
    }
}
} // namespace
Definition::Definition(const V& data) {
    auto spec = unbox(data);
    name = string(field(spec, "name"));
    require(portable_name(name), "invalid table identity");
    row = field(spec, "row");
    require(row.form && row.scalar() && row.kind == Kind::record, "a table needs a closed row form");
    key = selectors(field(spec, "key"));
    for (auto& k : key)
        require(ordered(selected(row, k)), "expected an orderable scalar key field");
    key_form = complete_record(key_of(row));
    table = "hap_row_" + digest(name).substr(0, 32);
    db::columns(row, "", columns);
    require(columns.size() <= 128, "too many indexed columns");
    identity = digest(name + "|" + pack(row) + joined(key));
}
std::string Definition::column(const std::string& name_) const {
    auto it = std::find(columns.begin(), columns.end(), name_);
    require(it != columns.end(), "unbound or unsupported query field");
    return "c" + std::to_string(it - columns.begin());
}
V Definition::key_of(const V& data) const {
    if (key.size() == 1)
        return selected(data, key.front());
    Fields parts;
    for (auto& k : key)
        parts.emplace(k, selected(data, k));
    return record(std::move(parts));
}
void Definition::validate_key(const V& id) const {
    if (id.form || !identical(describe_value(id), key_form))
        throw Error("invalidKey");
}
void Definition::validate_row(const V& value) const {
    Constraints seen;
    try {
        if (value.form || !conforms(value, row, seen))
            throw Error("invalidRow");
    } catch (const std::invalid_argument&) {
        throw Error("invalidRow");
    }
    validate_key(key_of(value));
}
const Definition& Schema::lookup(const V& table) const {
    Definition spec(table);
    auto it = tables.find(spec.name);
    require(it != tables.end() && it->second.identity == spec.identity, "unbound table definition");
    return it->second;
}
std::string Schema::definition_id(const Definition& d) const {
    std::string out = d.identity;
    auto [first, last] = relations.equal_range(d.name);
    for (auto i = first; i != last; ++i) {
        auto& rel = i->second;
        out += joined({rel.field, rel.parent, rel.target, rel.action});
    }
    return digest(out);
}
Schema::Schema(const V& spec) : version(index(field(spec, "version"))) {
    require(version > 0, "schema version must be positive");
    for (auto& x : items(field(spec, "tables"))) {
        Definition d(x);
        require(tables.emplace(d.name, d).second, "duplicate table");
    }
    // A worker can install just the durable queue and receipt tables.
    require(tables.size() <= 256, "invalid table count");
    // The sealed schema carries resolved names and a stable creation
    // order. Only physical columns and persistent identities live here.
    std::set<std::string> seen;
    for (auto& x : items(field(spec, "creation"))) {
        const auto& name = string(x);
        require(tables.contains(name) && seen.insert(name).second, "invalid table order");
        creation.push_back(name);
    }
    require(creation.size() == tables.size(), "cyclicRelations");
    for (auto& x : items(field(spec, "indexes"))) {
        auto& table = tables.at(string(field(x, "table")));
        auto name = string(field(x, "name"));
        auto fields = selectors(field(x, "fields"));
        for (auto& k : fields)
            (void)table.column(k);
        IndexSpec ix{name, table.name, fields, truth(field(x, "unique"))};
        require(indexes.emplace(name, ix).second, "duplicate index");
    }
    for (auto& x : items(field(spec, "relations"))) {
        auto& child = tables.at(string(field(x, "child")));
        auto& parent = tables.at(string(field(x, "parent")));
        auto source = string(field(x, "source")), target = string(field(x, "target"));
        (void)child.column(source);
        (void)parent.column(target);
        relations.emplace(child.name, Relation{source, parent.name, target, string(field(x, "action"))});
    }
    std::string canonical = std::to_string(version);
    for (auto& p : tables)
        canonical += definition_id(p.second);
    for (auto& [name, ix] : indexes)
        canonical += joined({name, ix.table, joined(ix.keys), ix.unique ? "1" : "0"});
    identity = digest(canonical);
}
History current(Engine& engine) {
    if (!engine.contains("hap_history"))
        return {};
    auto rows = engine.query("SELECT version,identity FROM hap_history ORDER BY version DESC LIMIT 1");
    if (rows.empty())
        return {};
    return {index(rows[0][0]), string(rows[0][1])};
}
std::string checked(Engine& engine, const Definition& d) {
    auto rows = engine.query("SELECT binding FROM hap_tables WHERE name=?", {text(d.name)});
    if (rows.size() != 1 || string(rows[0][0]) != d.identity)
        throw Error("incompatibleSchema");
    return d.table;
}
namespace {
void system_tables(Engine& e) {
    const auto t = e.text_type();
    e.execute("CREATE TABLE hap_history(version BIGINT PRIMARY KEY,identity TEXT NOT NULL)");
    e.execute(
        "CREATE TABLE hap_tables(name TEXT PRIMARY KEY,binding TEXT NOT NULL,definition TEXT NOT NULL)");
    e.execute("CREATE TABLE hap_indexes(name TEXT PRIMARY KEY,binding TEXT NOT NULL)");
    e.execute("CREATE TABLE hap_versions(name TEXT NOT NULL,entity " + t +
              " NOT NULL,revision TEXT NOT NULL,"
              "PRIMARY KEY(name,entity))");
    e.execute("CREATE TABLE hap_meta(id BIGINT PRIMARY KEY,epoch BIGINT NOT NULL)");
    e.execute("INSERT INTO hap_meta VALUES(1,0)");
    e.execute("CREATE TABLE hap_receipts(id " + t +
              " PRIMARY KEY,owner TEXT NOT NULL,input TEXT NOT NULL,"
              "reply TEXT NOT NULL,created BIGINT NOT NULL)");
    e.execute("CREATE TABLE hap_streams(id " + t +
              " PRIMARY KEY,identity TEXT NOT NULL,position BIGINT NOT NULL)");
    e.execute("CREATE TABLE hap_batches(id " + t +
              " NOT NULL,position BIGINT NOT NULL,binding TEXT NOT NULL,"
              "nextpos BIGINT NOT NULL,PRIMARY KEY(id,position))");
    e.execute(
        "CREATE TABLE hap_jobs(id " + t +
        " PRIMARY KEY,name TEXT NOT NULL,version BIGINT NOT NULL,"
        "payload TEXT NOT NULL,identity TEXT NOT NULL,attempts BIGINT NOT NULL,state TEXT NOT NULL,"
        "due BIGINT NOT NULL,fence BIGINT NOT NULL,expiry BIGINT NOT NULL,reason TEXT NOT NULL,business TEXT NOT NULL)");
    e.execute("CREATE INDEX hap_jobs_ready ON hap_jobs(state,due)");
    e.execute("CREATE TABLE hap_schedule(name TEXT PRIMARY KEY,nominal BIGINT NOT NULL)");
    e.execute("CREATE TABLE hap_replays(id TEXT NOT NULL,fence BIGINT NOT NULL,reason TEXT NOT NULL,"
              "PRIMARY KEY(id,fence))");
}
std::string fields(const Definition& d, const Strings& paths) {
    std::string sql;
    for (auto& f : paths)
        sql += (sql.empty() ? "" : ",") + d.column(f);
    return sql;
}
void create_table(Engine& engine, const Schema& schema, const Definition& d) {
    auto t = engine.text_type();
    auto sql = "CREATE TABLE " + d.table + "(entity " + t + " PRIMARY KEY,payload TEXT NOT NULL";
    for (auto& path : d.columns)
        sql += "," + d.column(path) + " " + t + " NOT NULL";
    sql += ",UNIQUE(" + fields(d, d.key) + ")";
    auto [first, last] = schema.relations.equal_range(d.name);
    for (auto i = first; i != last; ++i) {
        auto& rel = i->second;
        auto& parent = schema.tables.at(rel.parent);
        sql += ",FOREIGN KEY(" + d.column(rel.field) + ") REFERENCES " + parent.table + "(" +
               parent.column(rel.target) + ") ON DELETE " +
               (rel.action == "cascade" ? "CASCADE" : "RESTRICT");
    }
    engine.execute(sql + ")");
    engine.execute("INSERT INTO hap_tables VALUES(?,?,?)",
                   {text(d.name), text(d.identity), text(schema.definition_id(d))});
}
} // namespace
void bootstrap(Engine& engine) {
    system_tables(engine);
}
namespace {
std::string index_sql(const Schema& schema, const Schema::IndexSpec& ix) {
    auto& d = schema.tables.at(ix.table);
    return std::string("CREATE ") + (ix.unique ? "UNIQUE " : "") + "INDEX hap_ix_" +
           digest(ix.name).substr(0, 32) + " ON " + d.table + "(" + fields(d, ix.keys) + ")";
}
void add_tables(const Schema& schema, const std::set<std::string>& done, Steps& out) {
    for (auto& name : schema.creation) {
        if (done.contains(name))
            continue;
        out.actions.push_back("create table " + name);
        out.tables.push_back(name);
    }
}
} // namespace
Strings rebuild(Engine& engine, const Schema& schema) {
    Steps steps;
    add_tables(schema, {}, steps);
    system_tables(engine);
    Strings order;
    for (auto& name : steps.tables) {
        auto& table = schema.tables.at(name);
        create_table(engine, schema, table);
        order.push_back(table.table);
    }
    for (auto& pair : schema.indexes)
        engine.execute(index_sql(schema, pair.second));
    // The verified snapshot supplies the original definitions and epoch.
    engine.execute("DELETE FROM hap_tables");
    engine.execute("DELETE FROM hap_meta");
    return order;
}
Steps changes(Engine* engine, const Schema& schema, const History& from) {
    Steps out;
    if (schema.identity == from.identity)
        return out;
    if (from.version == INT64_MAX || schema.version != from.version + 1)
        throw Error("historyMismatch");
    std::set<std::string> done;
    std::map<std::string, std::string> existing;
    if (from.version) {
        for (auto& r : engine->query("SELECT name,definition FROM hap_tables")) {
            auto name = string(r[0]);
            auto it = schema.tables.find(name);
            if (it == schema.tables.end() || schema.definition_id(it->second) != string(r[1])) {
                out.destructive = true;
                out.actions.push_back("replace or remove table " + name);
            }
            if (it != schema.tables.end())
                done.insert(name);
        }
        for (auto& r : engine->query("SELECT name,binding FROM hap_indexes"))
            existing.emplace(string(r[0]), string(r[1]));
    } else
        out.actions.push_back("create system tables");
    add_tables(schema, done, out);
    for (auto& [name, ix] : schema.indexes) {
        if (auto pos = existing.find(name); pos != existing.end()) {
            if (pos->second != digest(index_sql(schema, ix))) {
                out.destructive = true;
                out.actions.push_back("replace index " + name);
            }
            existing.erase(pos);
        } else {
            out.actions.push_back("create index " + name);
            out.indexes.push_back(name);
        }
    }
    for (auto& pair : existing) {
        out.destructive = true;
        out.actions.push_back("remove index " + pair.first);
    }
    out.actions.push_back("record version " + std::to_string(schema.version));
    return out;
}
void migrate(Engine& engine, const Schema& schema, const History& from) {
    Transaction tx(engine, "serializable", true);
    auto state = current(engine);
    if (state.identity != from.identity || state.version != from.version)
        throw Error("stalePlan");
    if (state.identity == schema.identity) {
        tx.commit();
        return;
    }
    auto steps = changes(&engine, schema, state);
    if (steps.destructive)
        throw Error("destructiveChange");
    if (!state.version)
        system_tables(engine);
    for (auto& name : steps.tables)
        create_table(engine, schema, schema.tables.at(name));
    for (auto& name : steps.indexes) {
        auto sql = index_sql(schema, schema.indexes.at(name));
        engine.execute(sql);
        engine.execute("INSERT INTO hap_indexes VALUES(?,?)", {text(name), text(digest(sql))});
    }
    engine.execute("INSERT INTO hap_history VALUES(?,?)", {integer(schema.version), text(schema.identity)});
    tx.commit();
}
} // namespace hap::rt::lib::db
