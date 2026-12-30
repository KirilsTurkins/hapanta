#pragma once
#include "storage/values.hpp"

#include <map>
#include <set>

namespace hap::rt::lib::db::local {
// An uncommitted row lives in memory. A committed row can be paged in by
// address. The primary and secondary indexes never retain the row body.
struct Entry {
    uint64_t address = 0;
    uint32_t length = 0;
    std::shared_ptr<const Row> data;
};
using Slot = std::shared_ptr<Entry>;
struct Index {
    Key key;
    Positions positions;
    std::map<Row, std::set<Id>> entries;
    Index(const Layout& layout, Key definition);
    std::optional<Id> conflict(const Row& values, Id self = 0) const;
    void add(const Row& values, Id id);
    void erase(const Row& values, Id id);
};
struct Table {
    Layout layout;
    std::map<Id, Slot> rows;
    std::map<std::string, Index> indexes;
    Id sequence = 0;
    explicit Table(Layout schema);
    const Index* unique(const Strings& fields) const;
};
using Relation = std::shared_ptr<Table>;
enum class Edit : uint8_t { create = 1, drop, add_index, drop_index, store, erase };
struct Change {
    Edit edit;
    std::string name;
    Id id = 0;
    Slot entry;
    std::shared_ptr<const Layout> layout;
    Key index;
    Change(Edit op, std::string table) : edit(op), name(std::move(table)) {}
};
struct Volume;
struct Catalog {
    std::map<std::string, Relation> tables;
    std::vector<Change> pending;
    std::vector<std::function<void()>> undo;
    std::unique_ptr<Volume> file;
    bool broken = false;

    Catalog(const std::string& path, bool create);
    ~Catalog();
    void begin(bool write);
    void commit();
    void rollback(size_t position);
    void release() noexcept;
    void backup(const std::string& destination);
    void snapshot(const std::function<void(const Change&)>& emit) const;
    void verify();
    Table& table(const std::string& name) const;
    std::shared_ptr<const Row> read(const Slot& entry) const;
    void create(Layout layout);
    void drop(const std::string& name);
    void add_index(const std::string& table, Key spec);
    void drop_index(const std::string& index);
    void put(Table& relation, Id id, Row values);
    void erase(Table& relation, Id id, size_t depth = 0);
    void replay(Change change);

  private:
    void references(const Table& relation, const Row& row) const;
    void restrict_change(Table& table, const Row& prior, const Row* current, size_t depth);
    void replace(Table& table, Id id, const Slot& entry);
    void change(Change operation, bool loading);
};
} // namespace hap::rt::lib::db::local
