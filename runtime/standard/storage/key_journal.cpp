#include "standard/storage/db.hpp"
#include "standard/storage/key_journal.hpp"
#include "standard/security/security.hpp"

namespace hap::rt::lib {
namespace {
struct Stamp final : Opaque {
    std::weak_ptr<db::Pool> owner;
    std::string key, version;
    V type;
};
struct Durable final : KeyJournal {
    std::shared_ptr<db::Port> port;
    std::atomic<bool> initialize{};
    Durable(std::string config, db::Factory factory) {
        initialize = config.starts_with("init:");
        if (initialize)
            config.erase(0, 5);
        port = handle<db::Port>(db::grant(std::move(config), db::Role::journal, factory));
    }
    void schema(db::Engine& engine) {
        // Only an explicit provisioning grant is allowed to create the
        // storage file or table. A normal open never repairs missing data.
        if (!initialize)
            return;
        db::Transaction tx(engine, "serializable", true);
        engine.execute("CREATE TABLE IF NOT EXISTS hap_journal_v1 (k " + engine.text_type() +
                       " PRIMARY KEY,stamp " + engine.text_type() + " NOT NULL,payload TEXT NOT NULL)");
        tx.commit();
        initialize = false;
    }
    V token(const std::string& key, std::string stamp, const V& value) const {
        auto result = std::make_shared<Stamp>();
        result->owner = port->pool;
        result->key = key;
        result->version = std::move(stamp);
        result->type = describe_value(value);
        return resource(result);
    }
    V read(const V& key) override {
        auto name = string(key);
        if (name.size() > 1024)
            return outcome("rejected");
        try {
            db::Access access(port, initialize);
            schema(access.db());
            auto rows =
                access.db().query("SELECT stamp,payload FROM hap_journal_v1 WHERE k=?", {text(pack(key))}, 1);
            if (rows.empty())
                return outcome("absent");
            auto data = unpack(string(rows[0][1]));
            return tag("present",
                       record({{"value", data}, {"revision", token(name, string(rows[0][0]), data)}}));
        } catch (const db::Error&) {
            return outcome("unavailable");
        } catch (const std::invalid_argument&) {
            return outcome("unavailable");
        }
    }
    V exchange(const V& edit) override {
        auto key = field(edit, "key"), value = field(edit, "value"), expected = field(edit, "revision");
        auto name = string(key);
        if (name.size() > 1024 || value.form)
            return outcome("rejected");
        std::shared_ptr<Stamp> prior;
        if (!missing_revision(expected)) {
            if (expected.kind != Kind::opaque || !expected.scalar() || expected.form)
                return outcome("rejected");
            prior = std::dynamic_pointer_cast<Stamp>(expected.get<Resource>());
            if (!prior || prior->owner.lock() != port->pool || prior->key != name ||
                !identical(prior->type, describe_value(value)))
                return outcome("rejected");
        }
        try {
            auto payload = text(pack(value)), id = text(pack(key));
            auto stamp = random_hex(16);
            if (stamp.empty())
                return outcome("unavailable");
            auto receipt = token(name, stamp, value);
            db::Access access(port, initialize);
            auto& engine = access.db();
            schema(engine);
            db::Transaction tx(engine, engine.shared() ? "readCommitted" : "serializable");
            auto changed =
                prior
                    ? engine.execute("UPDATE hap_journal_v1 SET payload=?,stamp=? WHERE k=? AND stamp=?",
                                     {payload, text(stamp), id, text(prior->version)})
                    : engine.execute(
                          "INSERT INTO hap_journal_v1(k,stamp,payload) VALUES(?,?,?) ON CONFLICT(k) DO NOTHING",
                          {id, text(stamp), payload});
            if (!changed)
                return outcome("conflict");
            if (changed != 1)
                return outcome("unavailable");
            tx.commit();
            return tag("committed", receipt);
        } catch (const db::Error& e) {
            if (e.kind == "indeterminate" || e.kind == "conflict")
                return outcome(e.kind);
            return outcome("unavailable");
        } catch (const std::invalid_argument&) {
            return outcome("rejected");
        }
    }
};
} // namespace
V db::grant_journal(std::string config, Factory factory) {
    return resource(std::make_shared<Durable>(std::move(config), factory));
}
} // namespace hap::rt::lib
