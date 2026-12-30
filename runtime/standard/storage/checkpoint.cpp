#include "standard/storage/schema.hpp"
#include "standard/data/exports.hpp"

namespace hap::rt::lib::db {
namespace {
V progress(int64_t next, bool prior) {
    return tag("loaded", record({{"next", integer(next)}, {"prior", flag(prior)}}));
}
V load(Access& access, const V& options, Site site) {
    access.require_role({Role::database});
    auto stream = field(options, "stream");
    auto name = string(field(stream, "name"));
    if (name.empty() || name.size() > 256)
        return outcome("invalidStream");
    auto identity = text(digest(pack(stream)));
    auto id = text(name);
    auto rows = field(options, "rows");
    vector_data(rows);
    auto position = index(field(options, "position"));
    if (!rows.size() || position < 0 || uint64_t(position) > INT64_MAX - rows.size())
        return outcome("invalidBatch");
    auto edge = position + static_cast<int64_t>(rows.size());
    auto binding = text(digest(pack(rows)));
    auto& e = access.db();
    Transaction tx(e);
    auto state = e.query("SELECT identity,position FROM hap_streams WHERE id=?" +
                             std::string(e.shared() ? " FOR UPDATE" : ""),
                         {id}, 1);
    if (state.empty()) {
        if (position)
            return tag("gap", integer(0));
        e.execute("INSERT INTO hap_streams(id,identity,position) VALUES(?,?,0)", {id, identity});
    } else {
        if (!identical(state[0][0], identity))
            return outcome("changedStream");
        auto boundary = index(state[0][1]);
        if (boundary < position)
            return tag("gap", integer(boundary));
        if (position < boundary) {
            auto prior = e.query("SELECT binding,nextpos FROM hap_batches WHERE id=? AND position=?",
                                 {id, integer(position)}, 1);
            if (prior.empty() || !identical(prior[0][0], binding) || index(prior[0][1]) != edge)
                return outcome("changedBatch");
            return progress(edge, true);
        }
    }
    V reply;
    {
        Borrow scope;
        auto port = lend(access.port->pool, Role::transaction, scope);
        AtomicWrite guard(port);
        reply = run(field(options, "write"), port, rows, site);
    }
    if (!has(reply, "commit") || access.pool().consume("abort")) {
        if (!tx.rollback())
            return tag("rollbackFailed", reply);
        return has(reply, "commit") ? outcome("aborted") : reply;
    }
    access.pool().trace("checkpoint", integer(edge));
    e.execute("INSERT INTO hap_batches(id,position,binding,nextpos) VALUES(?,?,?,?)",
              {id, integer(position), binding, integer(edge)});
    if (e.execute("UPDATE hap_streams SET position=? WHERE id=? AND position=?",
                  {integer(edge), id, integer(position)}) != 1)
        return outcome("busy");
    context.poll();
    auto uncertain = [&] {
        return tag("indeterminate", record({{"stream", id}, {"position", integer(position)}}));
    };
    try {
        tx.commit();
    } catch (const Error& e1) {
        if (e1.kind == "indeterminate")
            return uncertain();
        throw;
    }
    if (access.pool().consume("loseAck"))
        return uncertain();
    return progress(edge, false);
}
} // namespace
} // namespace hap::rt::lib::db
namespace hap::rt::lib {
HAP_STD(pipeline,Load) {
    return db::guarded([&] {
        db::Access access(a);
        return db::load(access, b, site);
    });
}
} // namespace hap::rt::lib
