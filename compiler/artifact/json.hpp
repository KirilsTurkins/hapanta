#pragma once

#include "common/json_quote.hpp"

#include <cstdint>
#include <utility>

namespace hap::json {
// Only the wire adapter knows the field names. These helpers keep
// escaping and comma placement independent of the data model.
class Fields {
    std::ostream& out;
    bool first = true;
    void key(std::string_view name) {
        if (!std::exchange(first, false))
            out.put(',');
        quote_json(out, name);
        out.put(':');
    }

  public:
    explicit Fields(std::ostream& stream) : out(stream) {}
    void text(std::string_view name, std::string_view value) {
        key(name);
        quote_json(out, value);
    }
    void count(std::string_view name, uint64_t value) {
        key(name);
        out << value;
    }
    void flag(std::string_view name, bool value) {
        key(name);
        out << (value ? "true" : "false");
    }
    template <class Write> void object(std::string_view name, Write write) {
        key(name);
        out.put('{');
        Fields fields(out);
        write(fields);
        out.put('}');
    }
    template <class Range, class Write> void list(std::string_view name, const Range& rows, Write write) {
        key(name);
        out.put('[');
        bool head = true;
        for (const auto& row : rows) {
            if (!std::exchange(head, false))
                out.put(',');
            write(out, row);
        }
        out.put(']');
    }
    template <class Produce> void records(std::string_view name, Produce produce) {
        key(name);
        out.put('[');
        bool head = true;
        produce([&](auto write) {
            if (!std::exchange(head, false))
                out.put(',');
            out.put('{');
            Fields fields(out);
            write(fields);
            out.put('}');
        });
        out.put(']');
    }
    template <class Range, class Write> void records(std::string_view name, const Range& rows, Write write) {
        records(name, [&](auto append) {
            for (const auto& row : rows)
                append([&](Fields& fields) { write(fields, row); });
        });
    }
};
} // namespace hap::json
