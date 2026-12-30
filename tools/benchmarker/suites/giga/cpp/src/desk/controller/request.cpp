#include "request.hpp"
#include "../codec/json.hpp"
#include "../codec/xml.hpp"
#include "../domain/failure.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <sstream>
#include <stdexcept>

namespace desk {
std::size_t Request::parseHead(const std::string& headers) {
    auto require = [](bool valid) {
        if (!valid)
            throw std::runtime_error("invalid HTTP header");
    };
    std::istringstream in(headers);
    std::string line, protocol;
    std::getline(in, line);
    std::istringstream first(line);
    first >> method >> path >> protocol;
    require(protocol == "HTTP/1.1");
    int size = -1;
    std::string host;
    while (std::getline(in, line)) {
        require(line.ends_with('\r'));
        line.pop_back();
        auto pos = line.find(": ");
        require(pos != std::string::npos);
        auto key = line.substr(0, pos);
        std::ranges::transform(key, key.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        auto value = line.substr(pos + 2);
        if (key == "host")
            host = value;
        else if (key == "authorization")
            auth = value;
        else if (key == "accept")
            accept = value;
        else if (key == "content-type")
            media = value;
        else if (key == "content-length") {
            require(size == -1);
            auto end = value.data() + value.size();
            auto [p, ec] = std::from_chars(value.data(), end, size);
            require(ec == std::errc{} && p == end && size >= 0 && size <= 4096);
        }
    }
    require(host == "desk.test" && size >= 0);
    return static_cast<std::size_t>(size);
}

namespace {
template <class Read> auto decode(const Request& req, Read fields) {
    auto parse = [&](auto form) {
        auto result = fields(form);
        form.end();
        return result;
    };
    if (req.media == "application/json")
        return parse(JsonForm(req.body));
    if (req.media == "application/xml")
        return parse(XmlForm(req.body));
    throw Failure::media;
}
} // namespace

Request::Login Request::login() const {
    auto form = decode(*this, [](auto& in) { return Login{in.number("id"), in.text("key")}; });
    if (form.key.size() != 64 || form.key.find_first_not_of("0123456789abcdef") != std::string_view::npos)
        throw Failure::invalid;
    return form;
}

Create Request::create() const {
    auto form = decode(*this, [](auto& in) {
        return Create{in.number("id"), in.number("op"), in.number("priority"), in.text("title")};
    });
    if (!form.valid())
        throw Failure::invalid;
    return form;
}

Change Request::change() const {
    return decode(*this, [](auto& in) { return Change{in.number("op"), in.number("revision")}; });
}

Filter Request::filter() const {
    auto form =
        decode(*this, [](auto& in) { return Filter{in.number("priority"), std::string(in.text("state"))}; });
    if (!form.valid())
        throw Failure::invalid;
    return form;
}
} // namespace desk
