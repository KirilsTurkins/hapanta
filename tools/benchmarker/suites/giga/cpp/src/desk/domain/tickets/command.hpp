#pragma once

#include <algorithm>
#include <cctype>
#include <string_view>

namespace desk {
enum class Action { claim, resolve, reopen };

struct Create {
    int id, op, priority;
    std::string_view title;

    bool valid() const {
        auto allowed = [](unsigned char ch) {
            return std::isalnum(ch) || ch == ' ' || ch == '.' || ch == '-';
        };
        return priority >= 1 && priority <= 5 && !title.empty() && title.size() <= 60 &&
               std::ranges::all_of(title, allowed);
    }
};

struct Change {
    int op, revision;
};
} // namespace desk
