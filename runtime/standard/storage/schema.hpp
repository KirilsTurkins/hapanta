#pragma once
#include "standard/storage/db.hpp"
#include "standard/data/selector.hpp"

#include <set>

namespace hap::rt::lib::db {
struct Definition {
    std::string name, table, identity;
    Strings key, columns;
    V row, key_form;
    explicit Definition(const V& data);
    std::string column(const std::string& field) const;
    V key_of(const V& data) const;
    void validate_key(const V& id) const;
    void validate_row(const V& value) const;
};
struct Schema {
    int64_t version;
    std::string identity;
    std::map<std::string, Definition> tables;
    Strings creation;
    struct IndexSpec {
        std::string name, table;
        Strings keys;
        bool unique;
    };
    std::map<std::string, IndexSpec> indexes;
    struct Relation {
        std::string field, parent, target, action;
    };
    std::multimap<std::string, Relation> relations;
    explicit Schema(const V& spec);
    const Definition& lookup(const V& table) const;
    std::string definition_id(const Definition& table) const;
};
struct History {
    int64_t version = 0;
    std::string identity;
};
struct Steps {
    Strings actions, tables, indexes;
    bool destructive = false;
};
Steps changes(Engine* engine, const Schema& schema, const History& from);
History current(Engine& engine);
void bootstrap(Engine& engine);
Strings rebuild(Engine& engine, const Schema& schema);
void migrate(Engine& engine, const Schema& schema, const History& from);
std::string checked(Engine& engine, const Definition& table);
bool insert(Engine& engine, const Definition& table, const V& value);
} // namespace hap::rt::lib::db
