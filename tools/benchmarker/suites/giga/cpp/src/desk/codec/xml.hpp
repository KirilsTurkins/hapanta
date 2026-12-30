#pragma once

#include "json.hpp"
#include <string_view>

namespace desk {
// The desk profile accepts ordered scalar elements without any other markup.
class XmlForm {
    std::string_view rest;

    void take(std::string_view part) {
        if (!rest.starts_with(part))
            throw Failure::invalid;
        rest.remove_prefix(part.size());
    }

  public:
    explicit XmlForm(std::string_view body) : rest(body) {
        take("<request>");
    }
    std::string_view text(std::string_view name) {
        take("<");
        take(name);
        take(">");
        auto end = rest.find('<');
        if (end == std::string_view::npos)
            throw Failure::invalid;
        auto value = rest.substr(0, end);
        rest.remove_prefix(end);
        take("</");
        take(name);
        take(">");
        return value;
    }
    int number(std::string_view name) {
        return Cursor::identifier(text(name), Failure::invalid);
    }
    void end() {
        take("</request>");
        if (!rest.empty())
            throw Failure::invalid;
    }
};
} // namespace desk
