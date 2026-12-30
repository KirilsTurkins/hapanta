#pragma once

#include "../domain/tickets/command.hpp"
#include "../domain/watches/filter.hpp"
#include <cstddef>
#include <string>
#include <string_view>

namespace desk {
struct Request {
    std::string method, path, auth, media, accept, body;

    struct Login {
        int id;
        std::string_view key;
    };

    std::size_t parseHead(const std::string& headers);
    Login login() const;
    Create create() const;
    Change change() const;
    Filter filter() const;
};
} // namespace desk
