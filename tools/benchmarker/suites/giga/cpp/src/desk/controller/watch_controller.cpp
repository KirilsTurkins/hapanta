#include "watch_controller.hpp"
#include "../codec/json.hpp"
#include <utility>

namespace desk {
Response WatchController::handle(const Request& req) {
    constexpr std::string_view prefix = "/v1/watches/";
    auto tail = std::string_view(req.path).substr(prefix.size());
    const bool match = tail == "match";
    int id = match ? 0 : Cursor::identifier(tail, Failure::missing);
    if (match ? req.method != "POST" : (req.method != "GET" && req.method != "DELETE" && req.method != "PUT"))
        throw Failure::method;
    auto user = tokens.verify(req.auth);
    if (user.role != "agent")
        throw Failure::forbidden;
    if (match)
        return {200, watches.matching(user, req.filter())};

    bool put = req.method == "PUT";
    Watch rule = put ? Watch{id, req.filter()} : watches.lookup(user, id, req.method == "DELETE");
    bool created = put && watches.put(user, rule);
    return {created ? 201 : 200, std::move(rule)};
}
} // namespace desk
