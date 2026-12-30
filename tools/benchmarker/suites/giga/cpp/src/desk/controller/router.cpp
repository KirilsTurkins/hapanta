#include "router.hpp"
#include "../codec/json.hpp"
#include "../domain/failure.hpp"

namespace desk {
Route route(std::string_view path) {
    if (path == "/v1/session")
        return {Target::session, "POST", ""};
    if (path == "/v1/summary")
        return {Target::summary, "GET", "agent"};
    if (path == "/v1/tickets")
        return {Target::create, "POST", "member"};
    constexpr std::string_view prefix = "/v1/tickets/";
    if (!path.starts_with(prefix))
        throw Failure::missing;
    path.remove_prefix(prefix.size());
    auto end = path.find('/');
    int id = Cursor::identifier(path.substr(0, end), Failure::missing);
    if (end == std::string_view::npos)
        return {Target::read, "GET", "", id};
    std::string_view operation = path.substr(end);
    if (operation == "/claim")
        return {Target::change, "POST", "agent", id, Action::claim};
    if (operation == "/resolve")
        return {Target::change, "POST", "agent", id, Action::resolve};
    if (operation == "/reopen")
        return {Target::change, "POST", "member", id, Action::reopen};
    throw Failure::missing;
}
} // namespace desk
