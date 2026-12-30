#include "standard/web/http.hpp"
#include "standard/data/unicode.hpp"

#include <set>

namespace hap::rt::lib::http {
bool safe_value(std::string_view s) {
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= 32 && c < 127; });
}
bool token(std::string_view s) {
    return !s.empty() &&
           s.find_first_not_of(
               "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!#$%&'*+-.^_`|~") == s.npos;
}
bool owned(std::string_view key) {
    static const std::set<std::string_view> names{"host",
                                                  "connection",
                                                  "keep-alive",
                                                  "upgrade",
                                                  "te",
                                                  "transfer-encoding",
                                                  "trailer",
                                                  "content-length",
                                                  "content-encoding",
                                                  "expect",
                                                  "proxy-connection",
                                                  "proxy-authorization",
                                                  "proxy-authenticate",
                                                  "cookie",
                                                  "set-cookie",
                                                  "authorization",
                                                  "forwarded",
                                                  "x-real-ip",
                                                  "via",
                                                  "strict-transport-security",
                                                  "content-security-policy",
                                                  "x-frame-options",
                                                  "x-content-type-options",
                                                  "referrer-policy",
                                                  "location"};
    return names.contains(key) || key.starts_with("sec-") || key.starts_with("access-control-") ||
           key.starts_with("x-forwarded-") || key.starts_with("x-hapanta-local-");
}
bool safe_method(std::string_view method) {
    return method == "GET" || method == "HEAD" || method == "OPTIONS";
}
void Headers::add(std::string name, std::string value) {
    expect(token(name) && safe_value(value) && name.size() <= 256);
    expect(pairs.size() < field_limit && value.size() <= 8192, 431);
    pairs.emplace_back(lower_ascii(std::move(name)), std::move(value));
}
std::string Headers::one(std::string_view key) const {
    const std::string* found = nullptr;
    for (auto& pair : pairs)
        if (pair.first == key) {
            expect(!found);
            found = &pair.second;
        }
    return found ? *found : "";
}
Strings Headers::all(std::string_view key) const {
    Strings out;
    for (auto& pair : pairs)
        if (pair.first == key)
            out.push_back(pair.second);
    return out;
}
bool Headers::contains(std::string_view key) const {
    return std::any_of(pairs.begin(), pairs.end(), [&](auto& p) { return p.first == key; });
}
V Headers::as_value() const {
    Cells entries;
    for (auto& [k, v] : pairs)
        entries.push_back(record({{"name", text(k)}, {"value", text(v)}}));
    return list(entries, record_form({{"name", form(Kind::text)}, {"value", form(Kind::text)}}));
}
std::string Headers::wire() const {
    std::string s;
    for (auto& [name, value] : pairs) {
        s += name + ": " + value + "\r\n";
        expect(s.size() < header_limit, 431);
    }
    return s + "\r\n";
}
void append_user(Headers& dest, const V& pairs, bool response, bool allow_gzip) {
    for (auto& h : items(pairs)) {
        auto key = lower_ascii(string(field(h, "name")));
        if (allow_gzip && !response && key == "content-encoding") {
            expect(!dest.contains(key) && string(field(h, "value")) == "gzip");
            dest.add(key, "gzip");
            continue;
        }
        expect(!owned(key) && !(response && key == "content-type"));
        if (key == "content-type")
            expect(!dest.contains(key));
        dest.add(key, string(field(h, "value")));
    }
}
std::string component(std::string_view raw, bool form) {
    std::string encoded(raw);
    if (form)
        std::replace(encoded.begin(), encoded.end(), '+', ' ');
    auto decoded = unescape(encoded);
    expect(has(decoded, "decoded"));
    auto s = string(field(decoded, "decoded"));
    expect(s.find('\0') == s.npos);
    return s;
}
Strings segments(std::string_view path, bool pattern, bool encoded_keys) {
    expect(path.starts_with("/") && path.size() <= 8192);
    Strings out;
    if (path == "/")
        return out;
    while (!path.empty()) {
        path.remove_prefix(1);
        auto end = path.find('/');
        auto part = path.substr(0, end);
        expect(part.size() && part.size() <= 1024 && out.size() < 64);
        bool slot = pattern && part.front() == '{' && part.back() == '}';
        auto s = slot ? std::string(part) : component(part);
        // A fixed HTTPS peer may accept an opaque key after a literal
        // field name or as a segment beginning with an escaped sigil.
        // Keep the wire spelling. Never use this for routing or grants.
        auto eq = part.find('=');
        bool sigil = part.starts_with('%') && !s.empty() && std::string_view("!#$@").find(s.front()) != s.npos;
        bool key = encoded_keys && (sigil || (eq != part.npos && eq > 0 && eq < part.find('%')));
        expect(s != "." && s != ".." && s.find_first_of(key ? "\\" : "/\\?#") == s.npos);
        if (key)
            expect(s.find("/../") == s.npos && !s.ends_with("/..") && s.find("/./") == s.npos &&
                   !s.ends_with("/."));
        if (!slot)
            expect(s.find_first_of("{}") == s.npos);
        for (size_t i = 0; i < s.size(); ++i) {
            auto c = static_cast<unsigned char>(s[i]);
            expect(c >= 32 && c != 127);
            if (c == '%' && i + 2 < s.size())
                expect(hex_digit(s[i + 1]) < 0 || hex_digit(s[i + 2]) < 0);
        }
        out.push_back(std::move(s));
        if (end == path.npos)
            break;
        path.remove_prefix(end);
    }
    return out;
}
Pairs parameters(std::string_view query, bool form) {
    Pairs pairs;
    while (!query.empty()) {
        auto end = query.find('&');
        auto part = query.substr(0, end);
        auto sep = part.find('=');
        expect(part.size() && sep != 0 && pairs.size() < 256);
        auto key = component(part.substr(0, sep), form);
        expect(key.size() <= 256);
        pairs.emplace_back(std::move(key), sep == part.npos ? "" : component(part.substr(sep + 1), form));
        if (end == query.npos)
            break;
        query.remove_prefix(end + 1);
        expect(!query.empty());
    }
    return pairs;
}
Uri target(std::string_view input, bool encoded_keys) {
    Uri uri;
    expect(input.size() <= 8192, 414);
    expect(!parse_uri(input, uri) && !uri.has_authority && !uri.has_fragment && uri.scheme.empty());
    (void)segments(uri.path, false, encoded_keys);
    return uri;
}
Message request(const V& data, size_t limit, bool encoded_keys, bool allow_gzip) {
    Message msg;
    msg.method = string(field(data, "method"));
    msg.path = string(field(data, "path"));
    (void)target(msg.path, encoded_keys);
    expect(safe_method(msg.method) || msg.method == "POST" || msg.method == "PUT" || msg.method == "PATCH" ||
               msg.method == "DELETE",
           405);
    if (has(data, "headers"))
        append_user(msg.headers, field(data, "headers"), false, allow_gzip);
    msg.accept_gzip = allow_gzip && msg.headers.one("accept-encoding") == "gzip";
    auto body = option(data, "body", bytes(""));
    if (has(body, "next"))
        msg.source = body;
    else {
        expect(body.size() <= limit, 413);
        msg.body = octets(body);
    }
    expect(!safe_method(msg.method) || (!msg.streamed() && msg.body.empty()));
    return msg;
}
std::string status_line(int status) {
    expect(status >= 100 && status <= 599, 500);
    const char* label = "Response";
    switch (status) {
    case 100:
        label = "Continue";
        break;
    case 101:
        label = "Switching Protocols";
        break;
    case 200:
        label = "OK";
        break;
    case 201:
        label = "Created";
        break;
    case 202:
        label = "Accepted";
        break;
    case 204:
        label = "No Content";
        break;
    case 206:
        label = "Partial Content";
        break;
    case 301:
        label = "Moved Permanently";
        break;
    case 302:
        label = "Found";
        break;
    case 303:
        label = "See Other";
        break;
    case 304:
        label = "Not Modified";
        break;
    case 307:
        label = "Temporary Redirect";
        break;
    case 308:
        label = "Permanent Redirect";
        break;
    case 400:
        label = "Bad Request";
        break;
    case 401:
        label = "Unauthorized";
        break;
    case 403:
        label = "Forbidden";
        break;
    case 404:
        label = "Not Found";
        break;
    case 405:
        label = "Method Not Allowed";
        break;
    case 406:
        label = "Not Acceptable";
        break;
    case 408:
        label = "Request Timeout";
        break;
    case 409:
        label = "Conflict";
        break;
    case 410:
        label = "Gone";
        break;
    case 412:
        label = "Precondition Failed";
        break;
    case 413:
        label = "Content Too Large";
        break;
    case 414:
        label = "URI Too Long";
        break;
    case 415:
        label = "Unsupported Media Type";
        break;
    case 417:
        label = "Expectation Failed";
        break;
    case 421:
        label = "Misdirected Request";
        break;
    case 422:
        label = "Unprocessable Content";
        break;
    case 426:
        label = "Upgrade Required";
        break;
    case 429:
        label = "Too Many Requests";
        break;
    case 431:
        label = "Request Header Fields Too Large";
        break;
    case 500:
        label = "Internal Server Error";
        break;
    case 501:
        label = "Not Implemented";
        break;
    case 502:
        label = "Bad Gateway";
        break;
    case 503:
        label = "Service Unavailable";
        break;
    case 504:
        label = "Gateway Timeout";
        break;
    case 505:
        label = "HTTP Version Not Supported";
        break;
    }
    return "HTTP/1.1 " + std::to_string(status) + " " + label + "\r\n";
}
Response error(int status) {
    Response out;
    out.status = status;
    out.headers.add("cache-control", "no-store");
    return out;
}
void write_response(const net::Link& link, Response reply, bool head) {
    if (reply.started)
        return;
    reply.headers.add("connection", "close");
    reply.headers.add("x-content-type-options", "nosniff");
    reply.headers.add("referrer-policy", "no-referrer");
    reply.headers.add("x-frame-options", "DENY");
    if (reply.status >= 200 && reply.status != 204 && reply.status != 304)
        reply.headers.add("content-length", std::to_string(reply.body.size()));
    link->write(status_line(reply.status) + reply.headers.wire());
    if (!head && !reply.body.empty())
        link->write(reply.body);
}
} // namespace hap::rt::lib::http
