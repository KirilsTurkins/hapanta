#include "standard/storage/schema.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib::db {
V fixture(const V& options, Site site) {
    Fixture scope(options);
    auto spec = field(options, "schema");
    const bool queue = truth(field(options, "queue"));
    auto pool = std::make_shared<Pool>();
    pool->address = ":memory:";
    pool->factory = embedded_engine;
    pool->log = scope.log;
    pool->allow_sql = true;
    auto engine = pool->connect(true);
    if (queue && spec.kind == Kind::unit)
        bootstrap(*engine);
    else {
        Schema schema(spec);
        migrate(*engine, schema, {});
        for (auto& seed : items(field(options, "rows"))) {
            auto& table = schema.lookup(field(seed, "table"));
            require(insert(*engine, table, field(seed, "value")), "invalid fixture data");
        }
        pool->trace("schema", integer(schema.version));
    }
    pool->fault = string(field(options, "fault"));
    auto data = lend(pool, Role::database, scope);
    auto arg = queue ? record({{"database", data},
                               {"queue", lend(pool, Role::queue, scope)},
                               {"operator", lend(pool, Role::operations, scope)}})
                     : data;
    auto reply = run(field(options, "run"), arg, site);
    pool->engine.reset();
    engine.reset();
    return scope.observed(reply);
}
} // namespace hap::rt::lib::db
namespace hap::rt::lib {
HAP_STD(fixture,Storage) {
    return db::fixture(b, site);
}
} // namespace hap::rt::lib
