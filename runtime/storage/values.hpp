#pragma once
#include "standard/storage/db.hpp"

#include <optional>
#include <variant>

namespace hap::rt::lib::db::local {
// The on-disk tag is the index in this list. Changing the order requires
// a file format revision. All comparison keys are made of these cells.
using Blob = std::vector<uint8_t>;
using Value = std::variant<std::monostate, int64_t, double, std::string, Blob>;
using Row = std::vector<Value>;
using Id = uint64_t;
using Positions = std::vector<size_t>;
constexpr size_t max_row = 64u << 20, max_frame = 256u << 20;
inline bool null(const Value& x) {
    return x.index() == 0;
}
inline bool missing(const Row& row) {
    return std::any_of(row.begin(), row.end(), null);
}
inline void check(bool valid, const char* why = "statementFailed") {
    if (!valid)
        throw Error(why);
}
Value parameter(const V& x);
V hapanta(const Value& x);
Row project(const Row& source, const Positions& indices);
int64_t number(const Value& x);
Value arithmetic(const Value& a, const Value& b, char op);
int compare(const Value& a, const Value& b);

enum class Type : uint8_t { integer = 1, real, text, bytes };
struct Column {
    std::string name;
    Type type;
    bool required = false;
};
struct Key {
    std::string name;
    Strings names;
    bool unique = false;
    bool primary = false;
};
struct Reference {
    Strings fields;
    std::string parent;
    Strings target;
    bool cascade = false;
};
struct Layout {
    std::string name;
    std::vector<Column> columns;
    std::vector<Key> keys;
    std::vector<Reference> relations;
    void validate();
    size_t position(const std::string& field) const;
    Positions positions(const Strings& fields) const;
    void conform(Row& row) const;
};
} // namespace hap::rt::lib::db::local
