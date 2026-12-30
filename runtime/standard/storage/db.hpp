#pragma once
#include "standard/data/codec.hpp"
#include "standard/storage/fixture.hpp"

namespace hap::rt::lib::db {
struct Error final : std::exception {
    std::string kind;
    explicit Error(std::string name) : kind(std::move(name)) {}
    const char* what() const noexcept override {
        return kind.c_str();
    }
};
template <class F> V guarded(F fn) {
    try {
        return fn();
    } catch (const Error& e) {
        return outcome(e.kind);
    } catch (const ExternalEffect&) {
        return outcome("externalEffect");
    }
}
using Rows = std::vector<Cells>;
struct Cursor {
    Strings columns;
    virtual bool fetch(Cells&) = 0;
    virtual int64_t affected() const = 0;
    virtual ~Cursor() = default;
};
struct Schema;
// The authenticated image stays open through replay. A path is never
// resolved a second time between verification and import.
struct SnapshotSource {
    int64_t length = 0;
    virtual std::string read(uint64_t offset, size_t size) = 0;
    virtual ~SnapshotSource() = default;
};
struct Engine {
    virtual std::unique_ptr<Cursor> statement(const std::string&, const Cells&, bool user = false) = 0;
    virtual bool shared() const = 0;
    virtual bool active() const = 0;
    virtual bool connected() const {
        return true;
    }
    virtual bool failed() const {
        return false;
    }
    virtual void restore(SnapshotSource&, const Schema&) {
        throw Error("unsupported");
    }
    virtual bool contains(const std::string& table) = 0;
    virtual void verify() = 0;
    virtual void backup(const std::string&) = 0;
    virtual ~Engine() = default;
    std::string text_type() const {
        return shared() ? "TEXT COLLATE \"C\"" : "TEXT";
    }
    int64_t execute(const std::string& sql, const Cells& params = {});
    Rows query(const std::string& sql, const Cells& params = {}, size_t limit = 4096);
    void begin(const std::string& isolation = "serializable", bool exclusive = false);
    bool rollback() noexcept;
    void commit();
};
std::shared_ptr<Engine> embedded_engine(const std::string& file, bool create);
std::shared_ptr<Engine> postgres_engine(const std::string& service, bool create);
using Factory = std::shared_ptr<Engine> (*)(const std::string&, bool);
std::string substitute(const std::string& sql, bool postgres, bool user);
enum class Role { database, migration, queue, operations, session, transaction, recovery, reader, journal };
struct TableBinding;
struct Pool {
    Factory factory = nullptr;
    std::recursive_timed_mutex mutex;
    std::shared_ptr<Engine> engine;
    std::shared_ptr<const TableBinding> last_table;
    std::string address;
    bool allow_sql = false;
    bool active_cursor = false;
    bool leased = false;
    std::shared_ptr<Journal> log;
    std::string fault;
    std::shared_ptr<Engine> connect(bool create = false);
    void trace(std::string name, V detail = unit()) const {
        if (log)
            log->add(std::move(name), std::move(detail));
    }
    bool consume(std::string_view event);
};
struct Port final : Opaque {
    std::shared_ptr<Pool> pool;
    Role role = Role::database;
    std::shared_ptr<Lease> life;
    bool writing = false;
    void check() const;
};
struct Access {
    std::shared_ptr<Port> port;
    std::unique_lock<std::recursive_timed_mutex> lock;
    std::shared_ptr<Engine> engine;
    explicit Access(const V& arg, bool create = false);
    explicit Access(std::shared_ptr<Port> p, bool create = false);
    Engine& db() const {
        return *engine;
    }
    Pool& pool() const {
        return *port->pool;
    }
    void require_role(std::initializer_list<Role> allowed) const;
};
struct Transaction {
    Engine& engine;
    bool owns;
    explicit Transaction(Engine& db, const std::string& isolation = "serializable", bool exclusive = false);
    Transaction(const Transaction&) = delete;
    void commit();
    bool rollback();
    ~Transaction();
};
struct AtomicWrite {
    explicit AtomicWrite(const V& transaction) {
        check_effect();
        write_scope = transaction.get<Resource>();
    }
    AtomicWrite(const AtomicWrite&) = delete;
    ~AtomicWrite() {
        write_scope.reset();
    }
};
V grant(std::string config, Role role, Factory factory);
V grant_journal(std::string config, Factory factory);
V lend(const std::shared_ptr<Pool>& pool, Role role, const Borrow& scope);
} // namespace hap::rt::lib::db
