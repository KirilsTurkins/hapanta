#include "standard/storage/db.hpp"
#include "standard/security/grant.hpp"

namespace hap::rt::lib {
HAP_GRANT(database) {
    return db::grant(value, db::Role::database, db::embedded_engine);
}
HAP_GRANT(recovery) {
    return db::grant(value, db::Role::recovery, db::embedded_engine);
}
HAP_GRANT(migrate) {
    return db::grant(value, db::Role::migration, db::embedded_engine);
}
HAP_GRANT(queue) {
    return db::grant(value, db::Role::queue, db::embedded_engine);
}
HAP_GRANT(operator) {
    return db::grant(value, db::Role::operations, db::embedded_engine);
}
HAP_GRANT(journal) {
    return db::grant_journal(value, db::embedded_engine);
}
} // namespace hap::rt::lib
