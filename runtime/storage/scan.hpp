#pragma once
#include "storage/grammar.hpp"

namespace hap::rt::lib::db::local {
// Index selection only narrows the candidate set. Evaluation always
// rechecks the full predicate, including nulls and any residual terms.
struct Scan {
    using Tree = std::map<Row, std::set<Id>>;
    const Table& table;
    std::map<Id, Slot>::const_iterator row;
    const Index* index = nullptr;
    Row prefix;
    bool reverse = false, ordered = false;
    Tree::const_iterator begin{}, end{};
    const std::set<Id>* matches = nullptr;
    std::set<Id>::const_iterator it{};
    Scan(const Table& source, const Expression& filter, const Row& prior, size_t first,
         const std::vector<Sort>& order = {});
    Id next();
};
Labels labels(const Table& table, const std::string& alias);
std::unique_ptr<Cursor> select(Catalog& catalog, Statement plan, const Row& arguments);
} // namespace hap::rt::lib::db::local
