#include "standard/storage/db.hpp"
#include "standard/data/unicode.hpp"

#include <set>

namespace hap::rt::lib::db {
std::string substitute(const std::string& sql, bool postgres, bool user) {
    if (sql.empty() || sql.size() > 1048576 || sql.find('\0') != sql.npos)
        throw Error("statementFailed");
    if (user) {
        auto first = sql.find_first_not_of(" \t\r\n");
        if (first == sql.npos)
            throw Error("statementFailed");
        auto last = sql.find_first_of(" \t\r\n", first);
        auto word = lower_ascii(sql.substr(first, last - first));
        static const std::set<std::string> valid{"select", "insert", "update", "delete",
                                                 "create", "drop",   "alter",  "values"};
        if (!valid.contains(word))
            throw Error("denied");
    }
    std::string out;
    char quoted = 0;
    size_t number = 0;
    for (size_t i = 0; i < sql.size(); ++i) {
        const auto c = sql[i];
        if (quoted) {
            if (quoted == c)
                quoted = 0;
            out += c;
        } else if (c == '\'' || c == '"') {
            quoted = c;
            out += c;
        } else if (c == '?' && postgres)
            out += "$" + std::to_string(++number);
        else if (user && c == ';') {
            if (sql.find_first_not_of(" \t\r\n", i + 1) != sql.npos)
                throw Error("denied");
            break;
        } else if (user && ((c == '-' && sql[i + 1] == '-') || (c == '/' && sql[i + 1] == '*'))) {
            throw Error("denied");
        } else
            out += c;
    }
    if (quoted)
        throw Error("statementFailed");
    return out;
}
int64_t Engine::execute(const std::string& sql, const Cells& params) {
    auto cursor = statement(sql, params);
    Cells data;
    if (cursor->fetch(data))
        throw Error("unexpectedRows");
    return cursor->affected();
}
Rows Engine::query(const std::string& sql, const Cells& params, size_t limit) {
    auto cursor = statement(sql, params);
    Rows rows;
    Cells data;
    size_t total = 0;
    while (cursor->fetch(data)) {
        context.poll();
        if (rows.size() >= limit)
            throw Error("limit");
        for (auto& x : data)
            total += x.kind == Kind::text ? string(x).size() : x.size();
        if (total > (64u << 20))
            throw Error("limit");
        rows.push_back(std::move(data));
    }
    return rows;
}
void Engine::begin(const std::string& isolation, bool exclusive) {
    if (active())
        throw Error("nestedTransaction");
    if (shared()) {
        if (isolation == "serializable")
            execute("BEGIN ISOLATION LEVEL SERIALIZABLE");
        else if (isolation == "readCommitted")
            execute("BEGIN ISOLATION LEVEL READ COMMITTED");
        else if (isolation == "repeatableRead")
            execute("BEGIN ISOLATION LEVEL REPEATABLE READ");
        else
            throw Error("unsupportedIsolation");
        if (exclusive) {
            try {
                query("SELECT pg_advisory_xact_lock(827341215)");
            } catch (...) {
                rollback();
                throw;
            }
        }
    } else {
        if (isolation != "serializable")
            throw Error("unsupportedIsolation");
        execute(exclusive ? "BEGIN EXCLUSIVE" : "BEGIN IMMEDIATE");
    }
}
void Engine::commit() {
    // PostgreSQL can acknowledge a COMMIT with ROLLBACK after an earlier
    // failed statement. Never report that as a successful application write.
    if (!active() || failed())
        throw Error("aborted");
    try {
        execute("COMMIT");
    } catch (const Error& e) {
        if (e.kind == "unavailable")
            throw Error("indeterminate");
        throw;
    }
}
bool Engine::rollback() noexcept {
    try {
        if (active())
            execute("ROLLBACK");
        return !active();
    } catch (...) {
        return false;
    }
}
Transaction::Transaction(Engine& db, const std::string& isolation, bool exclusive)
    : engine(db), owns(!db.active()) {
    if (owns)
        db.begin(isolation, exclusive);
}
void Transaction::commit() {
    if (owns) {
        engine.commit();
        owns = false;
    }
}
bool Transaction::rollback() {
    if (!owns)
        return true;
    owns = false;
    return engine.rollback();
}
Transaction::~Transaction() {
    if (owns)
        engine.rollback();
}
std::shared_ptr<Engine> Pool::connect(bool create) {
    if (engine && !engine->connected() && !leased && !engine->active())
        engine.reset();
    if (!engine) {
        if (!factory)
            throw Error("unavailable");
        engine = factory(address, create || address == ":memory:");
    }
    return engine;
}
bool Pool::consume(std::string_view event) {
    if (fault != event)
        return false;
    fault.clear();
    return true;
}
void Port::check() const {
    if (life)
        life->check();
    if (pool->active_cursor)
        throw Error("cursorActive");
    if (pool->leased && role != Role::session && role != Role::transaction)
        throw Error("busy");
}
Access::Access(const V& arg, bool create) : Access(handle<Port>(arg), create) {}
Access::Access(std::shared_ptr<Port> p, bool create)
    : port(std::move(p)), lock(port->pool->mutex, std::defer_lock) {
    context.poll();
    if (!lock.try_lock_until(std::min(context.deadline, Monotonic::now() + std::chrono::seconds(2))))
        throw Error("busy");
    port->check();
    if (port->pool->consume("unavailable"))
        throw Error("unavailable");
    engine = port->pool->connect(create);
    if (engine->active() && port->role != Role::transaction)
        throw Error("busy");
}
void Access::require_role(std::initializer_list<Role> allowed) const {
    if (std::find(allowed.begin(), allowed.end(), port->role) == allowed.end())
        throw Error("denied");
}
V grant(std::string config, Role role, Factory factory) {
    auto port = std::make_shared<Port>();
    port->role = role;
    port->pool = std::make_shared<Pool>();
    if (role == Role::database && config.starts_with("sql:")) {
        config.erase(0, 4);
        port->pool->allow_sql = true;
    }
    require(!config.empty(), "database grant requires a local file or a PostgreSQL service");
    port->pool->factory = factory;
    port->pool->address = std::move(config);
    return resource(port);
}
V lend(const std::shared_ptr<Pool>& pool, Role role, const Borrow& scope) {
    auto port = std::make_shared<Port>();
    port->role = role;
    port->pool = pool;
    port->life = scope.life;
    return resource(port);
}
} // namespace hap::rt::lib::db
