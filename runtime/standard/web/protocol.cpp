#include "standard/web/http.hpp"
#include "standard/data/unicode.hpp"

#include <charconv>
#include <utility>

namespace hap::rt::lib::http {
namespace {
using View = std::string_view;
void spaces(View& input) {
    auto first = input.find_first_not_of(" \t");
    input.remove_prefix(std::min(first, input.size()));
}
void word(View& input) {
    auto n = input.find_first_of(" \t;=");
    expect(token(input.substr(0, n)));
    input.remove_prefix(std::min(n, input.size()));
}
void extensions(View text) {
    while (!text.empty()) {
        spaces(text);
        expect(text.starts_with(';'));
        text.remove_prefix(1);
        spaces(text);
        word(text);
        auto rest = text;
        spaces(rest);
        if (!rest.starts_with('='))
            continue;
        text = rest.substr(1);
        spaces(text);
        if (!text.starts_with('"')) {
            word(text);
            continue;
        }
        text.remove_prefix(1);
        for (;;) {
            expect(!text.empty());
            char c = text.front();
            text.remove_prefix(1);
            if (c == '"')
                break;
            if (c == '\\') {
                expect(!text.empty());
                c = text.front();
                text.remove_prefix(1);
            }
            expect(c == '\t' || (c >= ' ' && c < 127));
        }
    }
}
size_t numeric(View text, int radix = 10) {
    size_t value{};
    auto end = text.data() + text.size();
    auto result = std::from_chars(text.data(), end, value, radix);
    expect(result.ec == std::errc{} && result.ptr == end);
    return value;
}

// One message at a time. Header admission, payload consumption and handoff
// to an upgraded channel share this bounded buffer. A handler can reject
// a request after its head without allocating or draining its body.
struct Wire final : Reader {
    net::Link wire;
    enum class Framing { none, fixed, chunks, close };
    Framing framing = Framing::none;
    const bool server, skip;
    size_t limit, seen = 0, remaining = 0, overhead = 0;
    bool terminator = false;
    std::string buffer;
    size_t position = 0;

    Wire(net::Link link, bool reading_request, size_t maximum, bool head_only, bool allow_gzip)
        : wire(std::move(link)), server(reading_request), skip(head_only), limit(maximum) {
        for (size_t i = 0;; ++i) {
            expect(i < 6);
            header(allow_gzip);
            if (server || status >= 200 || status == 101)
                break;
            head = {};
            complete = false;
        }
    }
    bool refill() {
        context.poll();
        if (position < buffer.size())
            return true;
        position = 0;
        buffer = wire->read(8192);
        return !buffer.empty();
    }
    std::string line(size_t& budget, int code) {
        std::string result;
        for (;;) {
            expect(refill());
            auto end = buffer.find('\n', position);
            bool more = end == buffer.npos;
            auto n = (more ? buffer.size() : end + 1) - position;
            expect(n <= budget, code);
            budget -= n;
            result.append(buffer, position, n);
            position += n;
            if (!more)
                break;
        }
        expect(result.ends_with("\r\n"));
        result.resize(result.size() - 2);
        expect(result.find_first_of("\r\n") == result.npos);
        return result;
    }
    void fields(Headers& dest, size_t& budget, bool trailer) {
        for (;;) {
            auto storage = line(budget, 431);
            if (storage.empty())
                return;
            auto end = storage.find(':');
            expect(end != storage.npos && end != 0);
            expect(end <= 256, 431);
            auto key = lower_ascii(storage.substr(0, end));
            auto data = View(storage).substr(end + 1);
            spaces(data);
            if (!data.empty())
                data = data.substr(0, data.find_last_not_of(" \t") + 1);
            if (trailer)
                expect(!owned(key) && key != "content-type" && key != "content-range" &&
                       key != "content-location" && key != "www-authenticate" && key != "origin");
            dest.add(std::move(key), std::string(data));
        }
    }
    void request_line(View data) {
        auto sep = data.find(' ');
        expect(sep != data.npos && sep <= 64 && token(data.substr(0, sep)));
        head.method = data.substr(0, sep);
        data.remove_prefix(sep + 1);
        sep = data.find(' ');
        expect(sep != data.npos && sep > 0);
        expect(sep <= 8192, 414);
        head.path = data.substr(0, sep);
        expect(data.substr(sep + 1) == "HTTP/1.1", 505);
        (void)target(head.path);
    }
    void header(bool allow_gzip) {
        size_t budget = header_limit;
        auto start = line(budget, 431);
        bool http10 = false;
        if (server)
            request_line(start);
        else {
            auto s = View(start);
            http10 = s.starts_with("HTTP/1.0 ");
            expect((http10 || s.starts_with("HTTP/1.1 ")) && s.size() >= 13 && s[12] == ' ');
            expect(safe_value(s.substr(13)));
            status = static_cast<int>(numeric(s.substr(9, 3)));
            expect(status >= 100 && status < 600);
        }
        auto& headers = head.headers;
        fields(headers, budget, false);
        if (server) {
            expect(!headers.one("host").empty());
            expect(!headers.contains("expect"), 417);
        }
        if (headers.contains("content-encoding"))
            expect(!server && allow_gzip && lower_ascii(headers.one("content-encoding")) == "gzip", 415);
        (void)headers.one("content-type");
        const bool chunks = headers.contains("transfer-encoding");
        const bool sized = headers.contains("content-length");
        if (chunks)
            expect(!http10 && !sized && lower_ascii(headers.one("transfer-encoding")) == "chunked");
        if (sized)
            remaining = numeric(headers.one("content-length"));
        bool absent = !server && (status < 200 || status == 204);
        if (absent)
            expect(!chunks && !sized);
        if (absent || skip || status == 304 || (server && !chunks && !sized)) {
            framing = Framing::none;
            remaining = 0;
            complete = true;
        } else if (chunks)
            framing = Framing::chunks;
        else if (sized) {
            framing = Framing::fixed;
            complete = !remaining;
        } else
            framing = Framing::close;
        constrain(limit);
    }
    void constrain(size_t bytes) override {
        limit = std::min(bytes, limit);
        expect(seen <= limit && remaining <= limit - seen, 413);
    }
    void chunk() {
        size_t budget = 8192;
        if (terminator)
            expect(line(budget, 400).empty());
        auto data = line(budget, 400);
        overhead += 8192 - budget;
        expect(overhead <= limit + header_limit, 413);
        auto cut = data.find_first_of("; \t");
        remaining = numeric(View(data).substr(0, cut), 16);
        expect(remaining <= limit - seen, 413);
        if (cut != data.npos)
            extensions(View(data).substr(cut));
        if (remaining)
            terminator = true;
        else {
            size_t space = header_limit;
            fields(trailers, space, true);
            complete = true;
        }
    }
    std::string next() override {
        if (complete)
            return {};
        if (framing == Framing::chunks && !remaining)
            chunk();
        if (complete)
            return {};
        if (!refill()) {
            expect(framing == Framing::close);
            complete = true;
            return {};
        }
        auto n = buffer.size() - position;
        if (framing != Framing::close)
            n = std::min(n, remaining);
        expect(n <= limit - seen, 413);
        seen += n;
        auto start = position;
        position += n;
        if (framing != Framing::close) {
            remaining -= n;
            if (!remaining && framing == Framing::fixed)
                complete = true;
        }
        return buffer.substr(start, n);
    }
    std::string release() override {
        expect(complete);
        buffer.erase(0, position);
        position = 0;
        return std::exchange(buffer, {});
    }
};
struct Stored final : Reader {
    std::string data;
    explicit Stored(Response reply) {
        status = reply.status;
        head.headers = std::move(reply.headers);
        data = std::move(reply.body);
    }
    void constrain(size_t bytes) override {
        expect(data.size() <= bytes, 413);
    }
    std::string next() override {
        complete = true;
        return std::exchange(data, {});
    }
    std::string release() override {
        return {};
    }
};
} // namespace
std::string Reader::collect() {
    std::string result;
    while (!complete)
        result += next();
    return result;
}
Input receive(net::Link link, bool server, size_t limit, bool head_only, bool allow_gzip) {
    return std::make_shared<Wire>(std::move(link), server, limit, head_only, allow_gzip);
}
Input memory(Response reply) {
    return std::make_shared<Stored>(std::move(reply));
}
} // namespace hap::rt::lib::http
