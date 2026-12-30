#pragma once
#include "standard/network/network.hpp"
#include "standard/data/selector.hpp"
#include "standard/web/uri.hpp"

namespace hap::rt::lib::http {
using Pairs = std::vector<std::pair<std::string, std::string>>;
struct Reject {
    int status;
    explicit Reject(int code) : status(code) {}
};
inline void expect(bool ok, int status = 400) {
    if (!ok)
        throw Reject(status);
}
constexpr size_t header_limit = 32768, field_limit = 100, body_limit = 8u << 20;
struct Headers {
    Pairs pairs;
    void add(std::string name, std::string value);
    std::string one(std::string_view key) const;
    Strings all(std::string_view key) const;
    bool contains(std::string_view key) const;
    V as_value() const;
    std::string wire() const;
};
bool safe_value(std::string_view s);
bool token(std::string_view s);
bool owned(std::string_view key);
bool safe_method(std::string_view method);
void append_user(Headers& dest, const V& pairs, bool response, bool allow_gzip = false);
std::string component(std::string_view raw, bool form = false);
Strings segments(std::string_view path, bool pattern = false, bool encoded_keys = false);
Pairs parameters(std::string_view query, bool form = false);
Uri target(std::string_view input, bool encoded_keys = false);
struct Message {
    std::string method, path;
    Headers headers;
    std::string body;
    V source;
    bool accept_gzip = false;
    bool streamed() const {
        return source.kind != Kind::any;
    }
};
struct Response {
    int status = 200;
    Headers headers;
    std::string body;
    bool started = false;
};
std::string status_line(int status);
Response error(int status);
void write_response(const net::Link& link, Response reply, bool head = false);
Message request(const V& data, size_t limit, bool encoded_keys = false, bool allow_gzip = false);
struct Reader {
    Message head;
    Headers trailers;
    int status = 0;
    bool complete = false;
    virtual std::string next() = 0;
    virtual std::string release() = 0;
    virtual void constrain(size_t bytes) = 0;
    virtual ~Reader() = default;
    std::string collect();
};
using Input = std::shared_ptr<Reader>;
Input receive(net::Link link, bool server, size_t limit, bool head_only = false, bool allow_gzip = false);
Input memory(Response reply);
struct Transport {
    size_t limit = body_limit;
    std::shared_ptr<Lease> life;
    virtual Input send(Message message, Site site) = 0;
    virtual ~Transport() = default;
};
V client(std::shared_ptr<Transport> port, bool exchange);
V exchange(const V& client, const V& message, const V& callback, Site site);
} // namespace hap::rt::lib::http
