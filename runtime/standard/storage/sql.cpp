#include "standard/storage/db.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "standard/system/streams.hpp"
#include "standard/data/selector.hpp"
#include "standard/data/unicode.hpp"

#include <set>

namespace hap::rt::lib::db {
namespace {
struct Flag {
    bool& value;
    explicit Flag(bool& state) : value(state) {
        value = true;
    }
    ~Flag() {
        value = false;
    }
};
V sql_cell(const V& data, const V& type) {
    if (type.kind == Kind::alternative) {
        for (auto& item : type.get<Cells>()) {
            if (data.kind == Kind::unit && has(item, "null"))
                return tag("null", unit());
            if (data.kind != Kind::unit && has(item, "some"))
                return tag("some", sql_cell(data, field(item, "some")));
        }
        throw Error("bindingFailed");
    }
    if (data.kind == type.kind)
        return data;
    if (data.kind == Kind::integer) {
        auto n = index(data);
        if (type.kind == Kind::i32 && n >= INT32_MIN && n <= INT32_MAX)
            return stored(Kind::i32, Ints{static_cast<int32_t>(n)});
        if (type.kind == Kind::flag && (n == 0 || n == 1))
            return flag(n == 1);
        if (type.kind == Kind::rational)
            return stored(Kind::rational, Numbers{Exact(n)});
    }
    if (data.kind == Kind::f64 && type.kind == Kind::f32) {
        auto n = data.get<Doubles>()[0];
        if (double(float(n)) == n)
            return stored(Kind::f32, Singles{static_cast<float>(n)});
    }
    throw Error("bindingFailed");
}
void bind_schema(const V& type, const Strings& names) {
    if (!type.form || !type.scalar() || type.kind != Kind::record ||
        type.get<Fields>().size() != names.size())
        throw Error("bindingFailed");
    std::set<std::string> seen;
    for (auto& name : names)
        if (!seen.insert(name).second || !has(type, name))
            throw Error("bindingFailed");
}
V decode_row(const V& type, const Strings& names, const Cells& row) {
    Fields fields;
    for (size_t i = 0; i < names.size(); ++i)
        fields.emplace(names[i], sql_cell(row.at(i), field(type, names[i])));
    auto value = record(std::move(fields));
    Constraints seen;
    if (!conforms(value, type, seen))
        throw Error("bindingFailed");
    return value;
}
Cells parameters(const V& data) {
    positional(data);
    if (data.size() > 1024)
        throw Error("limit");
    return items(data);
}
V query(const V& input, const V& options, Site site, bool fetch) {
    Access access(input);
    access.require_role({Role::session, Role::transaction});
    if (!access.pool().allow_sql)
        throw Error("denied");
    auto sql = substitute(string(field(options, "statement")), false, true);
    auto pos = sql.find_first_not_of(" \t\r\n");
    auto first = lower_ascii(sql.substr(pos, sql.find_first_of(" \t\r\n", pos) - pos));
    if (fetch != (first == "select" || first == "values"))
        throw Error(fetch ? "expectedQuery" : "unexpectedRows");
    auto params = parameters(field(options, "params"));
    auto stmt = access.db().statement(sql, params, true);
    if (!fetch) {
        if (!stmt->columns.empty())
            throw Error("unexpectedRows");
        Cells row;
        if (stmt->fetch(row))
            throw Error("unexpectedRows");
        return tag("affected", integer(stmt->affected()));
    }
    auto type = field(options, "row");
    bind_schema(type, stmt->columns);
    Flag active(access.pool().active_cursor);
    Borrow scope;
    auto cursor = source(scope, [&stmt, type, i = size_t{}](Site) mutable {
        try {
            Cells row;
            if (!stmt->fetch(row))
                return outcome("end");
            if (i >= 100000)
                return read_error(i, "row budget");
            auto data = decode_row(type, stmt->columns, row);
            ++i;
            return tag("item", data);
        } catch (const Error& e) {
            return read_error(i, e.kind);
        } catch (const std::invalid_argument&) {
            return read_error(i, "bindingFailed");
        }
    });
    return run(field(options, "run"), cursor, site);
}
V with_transaction(Access& access, const std::string& isolation, const V& fn, Site site) {
    if (access.db().active())
        throw Error("nestedTransaction");
    Transaction transaction(access.db(), isolation);
    Borrow scope;
    auto tx = lend(access.port->pool, Role::transaction, scope);
    auto decision = run(fn, tx, site);
    scope.life->live = false;
    auto reply = field(decision, "reply");
    if (truth(field(decision, "publish"))) {
        context.poll();
        transaction.commit();
    } else if (!transaction.rollback()) {
        return tag("rollbackFailed", reply);
    }
    return reply;
}
} // namespace
} // namespace hap::rt::lib::db
namespace hap::rt::lib {
HAP_STD(sql,WithSession) {
    return db::guarded([&] {
        db::Access access(a);
        access.require_role({db::Role::database});
        if (!access.pool().allow_sql)
            throw db::Error("denied");
        db::Flag leased(access.pool().leased);
        Borrow scope;
        auto session = db::lend(access.port->pool, db::Role::session, scope);
        auto result = run(b, session, site);
        scope.life->live = false;
        if (!access.db().rollback())
            return tag("cleanupFailed", result);
        return result;
    });
}
HAP_STD(statement,Transact) {
    return db::guarded([&] {
        db::Access access(a);
        access.require_role({db::Role::session});
        return db::with_transaction(access, string(field(b, "isolation")), field(b, "run"), site);
    });
}
HAP_STD(statement,Run) {
    return db::guarded([&] { return db::query(a, b, site, has(b, "row")); });
}
} // namespace hap::rt::lib
