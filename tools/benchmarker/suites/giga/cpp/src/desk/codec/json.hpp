#pragma once

#include "../domain/failure.hpp"
#include <charconv>
#include <cstdint>
#include <string_view>

namespace desk {
// JSON fields are consumed in their specified order. A caller supplies the
// failure for this context (path, body or authenticated claims).
class Cursor {
    std::string_view rest;
    Failure error;

  public:
    explicit Cursor(std::string_view data, Failure onError = Failure::invalid) : rest(data), error(onError) {}
    void take(std::string_view text) {
        if (!rest.starts_with(text))
            throw error;
        rest.remove_prefix(text.size());
    }
    void end() const {
        if (!rest.empty())
            throw error;
    }
    std::string_view quoted() {
        take("\"");
        auto last = rest.find('"');
        if (last == std::string_view::npos)
            throw error;
        auto value = rest.substr(0, last);
        rest.remove_prefix(last + 1);
        return value;
    }
    std::uint64_t number(std::size_t min = 1, std::size_t max = 6) {
        if (rest.empty() || rest.front() < '1' || rest.front() > '9')
            throw error;
        std::uint64_t n;
        auto [last, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), n);
        auto width = static_cast<std::size_t>(last - rest.data());
        if (ec != std::errc{} || width < min || width > max)
            throw error;
        rest.remove_prefix(width);
        return n;
    }
    int id() {
        return static_cast<int>(number());
    }
    static int identifier(std::string_view text, Failure problem) {
        Cursor c(text, problem);
        int n = c.id();
        c.end();
        return n;
    }
};

class JsonForm {
    Cursor cursor;
    bool first = true;
    void key(std::string_view name) {
        cursor.take(first ? "{\"" : ",\"");
        first = false;
        cursor.take(name);
        cursor.take("\":");
    }

  public:
    explicit JsonForm(std::string_view body) : cursor(body) {}
    int number(std::string_view name) {
        key(name);
        return cursor.id();
    }
    std::string_view text(std::string_view name) {
        key(name);
        return cursor.quoted();
    }
    void end() {
        cursor.take("}");
        cursor.end();
    }
};
} // namespace desk
