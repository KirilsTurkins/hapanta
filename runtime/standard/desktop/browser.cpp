#include "standard/web/gateway.hpp"
#include "standard/desktop/views.hpp"

namespace hap::rt::lib::http {
namespace {
struct Browser {
    std::mutex guard;
    LocalClient port;
    std::map<std::string, std::string> tokens;
    explicit Browser(LocalClient p) : port(std::move(p)) {}
    void read_forms(std::string_view html) {
        tokens.clear();
        // Inspect the same serialized button and value as a no-script
        // browser. Raw page text cannot introduce a second element.
        constexpr std::string_view start = "<button type=\"submit\" formaction=\"";
        constexpr std::string_view csrf = "\" name=\"_csrf\" value=\"";
        for (;;) {
            auto pos = html.find(start);
            if (pos == html.npos)
                break;
            html.remove_prefix(pos + start.size());
            auto end = html.find('"');
            if (end == html.npos || !html.substr(end).starts_with(csrf))
                break;
            auto path = std::string(html.substr(0, end));
            html.remove_prefix(end + csrf.size());
            end = html.find('"');
            if (end == html.npos)
                break;
            if (end == 64)
                tokens.emplace(path, html.substr(0, end));
            html.remove_prefix(end + 1);
        }
    }
    V deliver(Message message, Site site) {
        auto response = port->visit(std::move(message), site);
        auto media = response.headers.one("content-type");
        auto html = media.starts_with("text/html") ? response.body : "";
        read_forms(html);
        return record({{"status", integer(response.status)},
                       {"html", text(std::move(html))},
                       {"location", text(response.headers.one("location"))},
                       {"actions", natural(tokens.size())}});
    }
    V visit(const V& arg, Site site) {
        std::lock_guard lock(guard);
        Message msg;
        msg.method = "GET";
        msg.path = string(arg);
        require(ui::local_target(msg.path), "the browser accepts only local targets");
        return deliver(std::move(msg), site);
    }
    V submit(const V& arg, Site site) {
        std::lock_guard lock(guard);
        Message msg;
        msg.method = "POST";
        msg.path = string(field(arg, "target"));
        require(ui::local_target(msg.path), "the browser accepts only local form targets");
        msg.headers.add("content-type", "application/x-www-form-urlencoded");
        msg.headers.add("origin", string(option(arg, "origin", text(port->origin))));
        std::string csrf;
        if (has(arg, "token"))
            csrf = string(field(arg, "token"));
        else if (tokens.contains(msg.path))
            csrf = tokens.at(msg.path);
        msg.body = "_csrf=" + escape(csrf);
        auto fields = field(arg, "fields");
        if (fields.kind != Kind::unit)
            for (auto& [key, value] : fields.get<Fields>())
                for (auto& item : sequence(value))
                    msg.body += "&" + escape(key) + "=" + escape(ui::plain(item));
        return deliver(std::move(msg), site);
    }
    V expire() {
        std::lock_guard lock(guard);
        std::lock_guard shared(port->guard);
        port->cookie = "__Host-hapanta=" + std::string(64, '0');
        port->principal.reset();
        return outcome("expired");
    }
};
} // namespace
V browser_client(const LocalClient& port, const Fixture& fixture) {
    auto browser = std::make_shared<Browser>(port);
    auto visit = fixture.verb([browser](P, P arg, Site site) { return browser->visit(*arg, site); });
    auto submit = fixture.verb([browser](P, P arg, Site site) { return browser->submit(*arg, site); });
    auto expire = fixture.verb([browser](P, P, Site) { return browser->expire(); });
    return record({{"visit", visit}, {"submit", submit}, {"expire", expire}});
}
} // namespace hap::rt::lib::http
