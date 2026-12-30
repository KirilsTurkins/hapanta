#include "standard/application/jobs.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::jobs {
using namespace db;
Task::Task(const V& data)
    : name(string(field(data, "name"))), version(index(field(data, "version"))),
      form(has(data, "form") ? field(data, "form") : field(data, "payload")), run(option(data, "run")) {
    require(!name.empty() && name.size() <= 128 && form.form && version > 0,
            "invalid job name, version or input form");
    identity = digest(pack(form));
}
bool Task::accepts(const V& value) const {
    Constraints seen;
    return !value.form && conforms(value, form, seen);
}
int64_t now() {
    using namespace std::chrono;
    return duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count();
}
V submit(Engine& e, const Task& task, const V& key, const V& payload, bool scheduled) {
    if (!task.accepts(payload))
        return outcome("invalidPayload");
    auto data = pack(payload);
    auto business = pack(key);
    if (business.size() > 1024 || data.size() > (1 << 20))
        return outcome("limit");
    auto id =
        text(digest(pack(record({{"name", text(task.name)}, {"key", key}, {"scheduled", flag(scheduled)}}))));
    Cells args{id,
               text(task.name),
               integer(task.version),
               text(data),
               text(task.identity),
               integer(now()),
               text(business)};
    auto changed =
        e.execute("INSERT INTO hap_jobs(id,name,version,payload,identity,attempts,state,due,fence,"
                  "expiry,reason,business) VALUES(?,?,?,?,?,0,'ready',?,0,0,'',?) ON CONFLICT(id) DO NOTHING",
                  args);
    if (!changed) {
        auto rows = e.query("SELECT version,payload,identity FROM hap_jobs WHERE id=?", {id}, 1);
        if (rows.empty())
            return outcome("busy");
        auto& row = rows.front();
        if (index(row[0]) != task.version || string(row[1]) != data || string(row[2]) != task.identity)
            return outcome("keyConflict");
    }
    return tag("enqueued", id);
}
namespace {
V enqueue(const V& port, const V& item, bool atomic) {
    Access access(port);
    access.require_role({atomic ? Role::transaction : Role::queue});
    auto& db = access.db();
    if (atomic && !db.active())
        throw Error("expired");
    auto key = field(item, "key");
    if (!key.scalar() || key.form ||
        !((key.kind == Kind::text && !string(key).empty()) || key.kind == Kind::record))
        return outcome("invalidKey");
    if (atomic && access.pool().consume("outbox"))
        return outcome("unavailable");
    Transaction tx(db);
    auto result = submit(db, Task(item), key, field(item, "payload"));
    if (!has(result, "enqueued"))
        return result;
    auto id = field(result, "enqueued");
    try {
        tx.commit();
    } catch (const Error& e) {
        if (e.kind == "indeterminate")
            return tag("indeterminate", id);
        throw;
    }
    access.pool().trace(atomic ? "stage" : "enqueue", id);
    if (!atomic && access.pool().consume("loseAck"))
        return tag("indeterminate", id);
    return result;
}
V attempts(Access& access, const V& query) {
    access.require_role({Role::operations});
    auto limit = count(field(query, "take"));
    if (!limit || limit > 1001)
        return outcome("limit");
    auto filter = field(query, "where");
    Cells values{field(query, "after")};
    std::string where = " WHERE id>?";
    for (auto k : {"name", "state"}) {
        if (!has(filter, k))
            continue;
        values.push_back(text(string(field(filter, k))));
        where += " AND " + std::string(k) + "=?";
    }
    auto rows =
        access.db().query("SELECT id,name,version,state,attempts,due,fence,expiry,reason FROM hap_jobs" +
                              where + " ORDER BY id LIMIT " + std::to_string(limit),
                          values, limit);
    Cells out;
    out.reserve(rows.size());
    Fields type{{"id", form(Kind::text)},          {"name", form(Kind::text)},
                {"version", form(Kind::integer)},  {"state", form(Kind::text)},
                {"attempts", form(Kind::integer)}, {"due", describe_value(instant(Integer(0)))},
                {"fence", form(Kind::integer)},    {"expiry", describe_value(instant(Integer(0)))},
                {"reason", form(Kind::text)}};
    for (auto& r : rows) {
        out.push_back(record({{"id", r[0]},
                              {"name", r[1]},
                              {"version", r[2]},
                              {"state", r[3]},
                              {"attempts", r[4]},
                              {"due", instant(whole(r[5]))},
                              {"fence", r[6]},
                              {"expiry", instant(whole(r[7]))},
                              {"reason", r[8]}}));
    }
    return tag("attempts", list(out, record_form(std::move(type))));
}
V replay(Access& access, const V& spec) {
    access.require_role({Role::operations});
    auto id = field(spec, "id"), fence = field(spec, "fence"), reason = field(spec, "reason");
    auto task = Task(unbox(field(spec, "task")));
    if (string(reason).empty() || string(reason).size() > 512)
        return outcome("invalidReason");
    auto& e = access.db();
    Transaction tx(e);
    auto changed =
        e.execute("UPDATE hap_jobs SET state='ready',due=?,reason='',attempts=0,fence=fence+1 "
                  "WHERE id=? AND fence=? AND state='quarantined' AND name=? AND version=? AND identity=?",
                  {integer(now()), id, fence, text(task.name), integer(task.version), text(task.identity)});
    if (!changed)
        return outcome("conflict");
    e.execute("INSERT INTO hap_replays(id,fence,reason) VALUES(?,?,?)", {id, fence, reason});
    tx.commit();
    access.pool().trace("replay", id);
    return tag("replayed", id);
}
} // namespace
std::optional<Job> claim(const V& queue, int64_t lease) {
    Access access(queue);
    access.require_role({Role::queue});
    auto& e = access.db();
    Transaction tx(e, e.shared() ? "readCommitted" : "serializable");
    auto t = now();
    auto due = integer(t);
    const auto suffix = e.shared() ? " FOR UPDATE SKIP LOCKED" : "";
    auto rows = e.query("SELECT id,name,version,identity,payload,business,attempts,fence FROM hap_jobs "
                        "WHERE (state='ready' AND due<=?) OR (state='leased' AND expiry<=?) "
                        "ORDER BY due,id LIMIT 1" +
                            std::string(suffix),
                        {due, due}, 1);
    if (rows.empty()) {
        tx.commit();
        return {};
    }
    auto& r = rows[0];
    Job job{string(r[0]),    string(r[1]),    string(r[3]),         index(r[2]),
            index(r[6]) + 1, index(r[7]) + 1, unpack(string(r[4])), unpack(string(r[5]))};
    if (!e.execute("UPDATE hap_jobs SET state='leased',attempts=attempts+1,fence=fence+1,expiry=? "
                   "WHERE id=? AND fence=?",
                   {integer(t + lease), r[0], r[7]}))
        throw Error("busy");
    tx.commit();
    access.pool().trace("claim", record({{"id", r[0]}, {"fence", integer(job.fence)}}));
    return job;
}
bool renew(const V& queue, const Job& job, int64_t lease) {
    Access access(queue);
    auto t = now();
    return access.db().execute(
               "UPDATE hap_jobs SET expiry=? WHERE id=? AND fence=? AND state='leased' AND expiry>?",
               {integer(t + lease), text(job.id), integer(job.fence), integer(t)}) == 1;
}
bool finish(const V& queue, const Job& job, const std::string& state, int64_t delay,
            const std::string& reason) {
    Access access(queue);
    auto t = now();
    if (access.pool().consume("crashAfterEffect")) {
        // Leave the same durable entry for redelivery, with no acknowledgement.
        access.db().execute("UPDATE hap_jobs SET expiry=0 WHERE id=? AND fence=? AND state='leased'",
                            {text(job.id), integer(job.fence)});
        access.pool().trace("lostAck", text(job.id));
        return false;
    }
    auto changed = access.db().execute(
        "UPDATE hap_jobs SET state=?,due=?,reason=?,expiry=0 "
        "WHERE id=? AND fence=? AND state='leased' AND expiry>?",
        {text(state), integer(t + delay), text(reason), text(job.id), integer(job.fence), integer(t)});
    if (changed)
        access.pool().trace(state, text(job.id));
    return changed == 1;
}
} // namespace hap::rt::lib::jobs
namespace hap::rt::lib {
HAP_STD(jobs,Enqueue) {
    return db::guarded([&] { return jobs::enqueue(a, b, false); });
}
HAP_STD(jobs,EnqueueIn) {
    return db::guarded([&] { return jobs::enqueue(a, b, true); });
}
HAP_STD(queue,Attempts) {
    return db::guarded([&] {
        db::Access access(a);
        return jobs::attempts(access, b);
    });
}
HAP_STD(jobs,Replay) {
    return db::guarded([&] {
        db::Access access(a);
        return jobs::replay(access, b);
    });
}
} // namespace hap::rt::lib
