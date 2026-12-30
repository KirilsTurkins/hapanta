#include "response.hpp"
#include <format>
#include <iterator>
#include <stdexcept>

namespace desk {
namespace {
std::string_view reason(int code) {
    switch (code) {
    case 200:
        return "OK";
    case 201:
        return "Created";
    case 400:
        return "Bad Request";
    case 401:
        return "Unauthorized";
    case 403:
        return "Forbidden";
    case 404:
        return "Not Found";
    case 405:
        return "Method Not Allowed";
    case 406:
        return "Not Acceptable";
    case 409:
        return "Conflict";
    case 415:
        return "Unsupported Media Type";
    case 500:
        return "Internal Server Error";
    default:
        throw std::logic_error("unknown response code");
    }
}

Response error(int code, std::string_view text) {
    return {code, Response::Problem{text}};
}

// Domain values have already been checked against the protocol's ASCII alphabet.
class Writer {
    bool xml;
    std::string body;

    template <class T> void field(std::string_view name, const T& value, bool quoted = false) {
        auto out = std::back_inserter(body);
        if (xml)
            std::format_to(out, "<{}>{}</{}>", name, value, name);
        else {
            auto quote = quoted ? "\"" : "";
            std::format_to(out, "{}\"{}\":{}{}{}", body.size() == 1 ? "" : ",", name, quote, value, quote);
        }
    }

  public:
    explicit Writer(bool asXml) : xml(asXml), body(xml ? "<response>" : "{") {}
    void write(Response::Problem p) {
        field("error", p.reason, true);
    }
    void write(const Response::Session& s) {
        field("token", s.token, true);
    }
    void write(const Ticket& t) {
        field("agent", t.agent);
        field("id", t.id);
        field("owner", t.owner);
        field("priority", t.priority);
        field("revision", t.revision);
        field("state", t.state, true);
        field("title", t.title, true);
    }
    void write(Summary totals) {
        field("claimed", totals.claimed);
        field("open", totals.open);
        field("resolved", totals.resolved);
    }
    void write(const Watch& w) {
        field("id", w.id);
        field("priority", w.filter.priority);
        field("state", w.filter.state, true);
    }
    void write(const std::vector<int>& ids) {
        body += xml ? "<ids>" : "\"ids\":[";
        for (auto id : ids) {
            if (xml)
                field("id", id);
            else {
                if (body.back() != '[')
                    body.push_back(',');
                std::format_to(std::back_inserter(body), "{}", id);
            }
        }
        body += xml ? "</ids>" : "]";
    }
    const std::string& finish() {
        body += xml ? "</response>" : "}";
        return body;
    }
};
} // namespace

Response Response::failure(Failure fault) {
    switch (fault) {
    case Failure::invalid:
        return error(400, "invalid_body");
    case Failure::denied:
        return error(401, "unauthenticated");
    case Failure::forbidden:
        return error(403, "forbidden");
    case Failure::missing:
        return error(404, "not_found");
    case Failure::method:
        return error(405, "method_not_allowed");
    case Failure::unacceptable:
        return error(406, "not_acceptable");
    case Failure::media:
        return error(415, "unsupported_media");
    case Failure::duplicate_ticket:
        return error(409, "duplicate_ticket");
    case Failure::stale:
        return error(409, "stale_revision");
    case Failure::invalid_state:
        return error(409, "invalid_state");
    case Failure::duplicate_operation:
        return error(409, "duplicate_operation");
    case Failure::watch_limit:
        return error(409, "watch_limit");
    case Failure::storage:
        return error(500, "storage_error");
    }
    throw std::logic_error("unmapped failure");
}

std::string Response::encode(bool xml) const {
    Writer writer(xml);
    std::visit([&](const auto& data) { writer.write(data); }, value);
    const auto& body = writer.finish();
    const char* type = xml ? "application/xml" : "application/json";
    const char* challenge = code == 401 ? "WWW-Authenticate: Bearer realm=\"desk\"\r\n" : "";
    return std::format("HTTP/1.1 {} {}\r\nContent-Type: {}\r\nContent-Length: {}\r\n{}\r\n{}", code,
                       reason(code), type, body.size(), challenge, body);
}
} // namespace desk
