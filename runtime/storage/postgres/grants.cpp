#include "standard/storage/db.hpp"
#include "standard/security/grant.hpp"

namespace hap::rt::lib {
HAP_GRANT(pg_database) {
    return db::grant(value, db::Role::database, db::postgres_engine);
}
HAP_GRANT(pg_recovery) {
    return db::grant(value, db::Role::recovery, db::postgres_engine);
}
HAP_GRANT(pg_migrate) {
    return db::grant(value, db::Role::migration, db::postgres_engine);
}
HAP_GRANT(pg_queue) {
    return db::grant(value, db::Role::queue, db::postgres_engine);
}
HAP_GRANT(pg_operator) {
    return db::grant(value, db::Role::operations, db::postgres_engine);
}
HAP_GRANT(pg_journal) {
    return db::grant_journal(value, db::postgres_engine);
}
} // namespace hap::rt::lib
