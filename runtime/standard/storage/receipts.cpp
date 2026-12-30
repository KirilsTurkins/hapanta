#include "standard/storage/db.hpp"
#include "standard/data/providers.hpp"
#include <chrono>
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::db {
namespace {
using namespace std::chrono;
struct RequestId {
    V receipt;
    std::string owner, id;
    int64_t retention;
    explicit RequestId(const V& options)
        : receipt(field(options, "receipt")), owner(digest(pack(field(receipt, "owner")))),
          id(digest(pack(receipt))), retention(index(field(options, "retention"))) {}
};
auto seconds_now() {
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}
Rows prior(Engine& e, const RequestId& key) {
    return e.query("SELECT input,reply,created FROM hap_receipts WHERE id=? AND owner=?",
                   {text(key.id), text(key.owner)}, 1);
}
V outcome_of(Access& access, const V& b) {
    access.require_role({Role::database});
    RequestId key(b);
    auto rows = prior(access.db(), key);
    if (rows.empty() || index(rows[0][2]) < seconds_now() - key.retention)
        return outcome("unknown");
    return tag("recorded", unpack(string(rows[0][1])));
}
V once(Access& access, const V& options, Site site) {
    access.require_role({Role::database});
    auto& e = access.db();
    auto& pool = access.pool();
    RequestId key(options);
    auto input = pack(field(options, "input"));
    if (input.size() > (1 << 20))
        return outcome("limit");
    Transaction tx(e);
    pool.trace("begin");
    const auto now = seconds_now();
    if (e.shared()) {
        // A non-blocking advisory lock refuses a concurrent delivery
        // before any application code runs. The receipt is authoritative.
        uint64_t n = 0;
        for (size_t i = 0; i < 15; ++i)
            n = 16 * n + static_cast<unsigned>(hex_digit(key.id[i]));
        auto row = e.query("SELECT pg_try_advisory_xact_lock(?)", {natural(n)});
        if (!truth(row.at(0).at(0)))
            return outcome("pending");
    }
    auto rows = prior(e, key);
    if (!rows.empty()) {
        if (index(rows[0][2]) < now - key.retention)
            return outcome("expired");
        if (string(rows[0][0]) != input)
            return outcome("keyConflict");
        pool.trace("replay");
        return unpack(string(rows[0][1]));
    }
    auto quota = e.query("SELECT COUNT(*) FROM hap_receipts WHERE owner=? AND created>=?",
                         {text(key.owner), integer(now - key.retention)});
    if (index(quota[0][0]) >= index(field(options, "quota")))
        return outcome("quota");
    Borrow scope;
    auto port = lend(access.port->pool, Role::transaction, scope);
    V result;
    {
        AtomicWrite guard(port);
        result = run(field(options, "run"), port, site);
    }
    scope.life->live = false;
    if (!has(result, "commit") || pool.consume("abort")) {
        bool ok = tx.rollback();
        pool.trace(ok ? "rollback" : "rollbackFailed");
        if (!ok)
            return tag("rollbackFailed", result);
        return has(result, "commit") ? outcome("aborted") : result;
    }
    auto reply = field(result, "commit");
    auto data = pack(reply);
    if (data.size() > (1 << 20))
        return outcome("limit");
    e.execute("INSERT INTO hap_receipts(id,owner,input,reply,created) VALUES(?,?,?,?,?)",
              {text(key.id), text(key.owner), text(input), text(data), integer(now)});
    context.poll();
    try {
        tx.commit();
    } catch (const Error& error) {
        if (error.kind == "indeterminate")
            return tag("indeterminate", key.receipt);
        throw;
    }
    pool.trace("commit");
    if (pool.consume("loseAck"))
        return tag("indeterminate", key.receipt);
    return reply;
}
} // namespace
} // namespace hap::rt::lib::db
namespace hap::rt::lib {
HAP_STD(storage,Once) {
    return db::guarded([&] {
        db::Access access(a);
        return db::once(access, b, site);
    });
}
HAP_STD(storage,Receipt) {
    return db::guarded([&] {
        db::Access access(a);
        return db::outcome_of(access, b);
    });
}
} // namespace hap::rt::lib
