#pragma once

#include "../domain/failure.hpp"
#include "../domain/tickets/ticket.hpp"
#include "../domain/watches/watch.hpp"
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace desk {
struct Response {
    struct Problem {
        std::string_view reason;
    };
    struct Session {
        std::string token;
    };
    int code;
    std::variant<Problem, Session, Ticket, Summary, Watch, std::vector<int>> value;

    static Response failure(Failure);
    std::string encode(bool xml) const;
};
} // namespace desk
