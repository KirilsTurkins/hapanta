#include "storage/grammar.hpp"
#include "standard/data/unicode.hpp"

namespace hap::rt::lib::db {
namespace local {
namespace {
struct Empty final : Cursor {
    bool fetch(Cells&) override {
        return false;
    }
    int64_t affected() const override {
        return 0;
    }
};
// An implicit read transaction ends on every way out of the callback,
// including a short read, an exception or an abandoned stream.
struct Reading final : Cursor {
    std::shared_ptr<Catalog> catalog;
    std::unique_ptr<Cursor> input;
    Reading(std::shared_ptr<Catalog> storage, std::unique_ptr<Cursor> cursor)
        : catalog(std::move(storage)), input(std::move(cursor)) {
        columns = input->columns;
    }
    bool fetch(Cells& row) override {
        return input->fetch(row);
    }
    int64_t affected() const override {
        return input->affected();
    }
    ~Reading() override {
        input.reset();
        catalog->release();
    }
};
struct Embedded final : Engine {
    std::shared_ptr<Catalog> catalog;
    bool transaction = false;
    std::map<std::string, Statement> cache;
    Embedded(const std::string& path, bool create) : catalog(std::make_shared<Catalog>(path, create)) {}
    bool active() const override {
        return transaction;
    }
    bool failed() const override {
        return catalog->broken;
    }
    bool shared() const override {
        return false;
    }

    Statement prepare(const std::string& sql, bool user) {
        // Only compiler-owned, parameterized statements may enter the
        // cache. No client literals or bound values survive a session.
        if (user || sql.size() > 4096)
            return parse(sql);
        auto it = cache.find(sql);
        if (it != cache.end())
            return it->second;
        auto plan = parse(sql);
        if (cache.size() >= 128)
            cache.clear();
        cache.emplace(sql, plan);
        return plan;
    }
    std::unique_ptr<Cursor> statement(const std::string& sql, const Cells& params, bool user) override {
        auto plan = prepare(sql, user);
        if (plan.command == Command::begin || plan.command == Command::commit ||
            plan.command == Command::rollback) {
            check(!user && params.empty(), "denied");
            auto done = std::make_unique<Empty>();
            if (plan.command == Command::begin) {
                check(!transaction, "nestedTransaction");
                catalog->begin(true);
                transaction = true;
            } else {
                check(transaction, "aborted");
                if (plan.command == Command::commit)
                    catalog->commit();
                else {
                    catalog->rollback(0);
                    catalog->release();
                }
                transaction = false;
            }
            return done;
        }
        check(!catalog->broken, "unavailable");
        Row args;
        for (auto& value : params)
            args.push_back(parameter(value));
        auto mark = catalog->pending.size();
        bool reading = plan.read();
        if (!transaction)
            catalog->begin(!reading);
        try {
            auto result = evaluate(*catalog, std::move(plan), args);
            if (!transaction) {
                if (reading)
                    return std::make_unique<Reading>(catalog, std::move(result));
                catalog->commit();
            }
            return result;
        } catch (...) {
            catalog->rollback(mark);
            if (!transaction)
                catalog->release();
            throw;
        }
    }
    template <class F> void inspect(F work) {
        if (transaction) {
            work();
            return;
        }
        catalog->begin(false);
        try {
            work();
        } catch (...) {
            catalog->release();
            throw;
        }
        catalog->release();
    }
    bool contains(const std::string& name) override {
        bool found = false;
        inspect([&] { found = catalog->tables.contains(name); });
        return found;
    }
    void verify() override {
        inspect([&] { catalog->verify(); });
    }
    void backup(const std::string& path) override {
        check(!transaction, "busy");
        inspect([&] { catalog->backup(path); });
    }
};
} // namespace
} // namespace local
std::shared_ptr<Engine> embedded_engine(const std::string& path, bool create) {
    return std::make_shared<local::Embedded>(path, create);
}
} // namespace hap::rt::lib::db
