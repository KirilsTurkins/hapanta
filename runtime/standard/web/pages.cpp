#include "standard/web/gateway.hpp"
#include "standard/web/html.hpp"

namespace hap::rt::lib::http {
namespace {
Response render(const V& handler, const V& screen, const V& input, const V& result,
                const std::shared_ptr<auth::Binding>& actor, const V& issues, Site site) {
    if (has(result, "status") || has(result, "reply"))
        return response(result);
    html::Layout layout;
    if (screen.kind != Kind::any) {
        auto bindings = field(screen, "bindings");
        for (auto& item : items(bindings)) {
            auto action = string(field(item, "action"));
            auto path = string(field(item, "target"));
            // Only a local target may receive a token for this session.
            expect(ui::local_target(path) && path.find('?') == path.npos, 500);
            const auto schema = field(item, "form");
            const auto fields = schema.kind == Kind::unit ? Fields{} : schema.get<Fields>();
            layout.actions.emplace(action, html::Action{path, actor->token(path), fields});
        }
    }
    auto invalid = issues.kind != Kind::any;
    if (invalid) {
        auto drafts = field(input, "body");
        if (drafts.kind == Kind::record)
            layout.drafts = drafts.get<Fields>();
        for (auto& issue : items(issues))
            layout.issues.emplace(string(field(issue, "field")), string(field(issue, "code")));
    }
    auto title = string(option(result, "title", option(handler, "title", text("Hapanta"))));
    auto lang = string(option(result, "lang", option(handler, "lang", text("en"))));
    auto model = layout.document(option(result, "view", result), title, lang, site);
    auto html = apply(field(handler, "render"), model, site);
    auto reply = error(invalid ? 422 : 200);
    reply.headers.add("content-type", "text/html; charset=utf-8");
    reply.headers.add(
        "content-security-policy",
        "default-src 'none'; style-src 'unsafe-inline'; img-src data:; form-action 'self'; base-uri 'none'; frame-ancestors 'none'");
    reply.body = string(html);
    return reply;
}
Response invalid_form(const Endpoint& endpoint, const V& input, const V& issues,
                      const std::shared_ptr<auth::Binding>& actor, Site site) {
    if (endpoint.screen.kind == Kind::any)
        return error(422);
    auto view = unbox(field(endpoint.screen, "page"));
    auto handler = field(view, "handler");
    // A pure error view may use the submitted fields. Never replay a
    // request, or expose a page requiring different read privileges.
    if (!boolean(field(endpoint.screen, "literal")))
        return error(422);
    auth::Policy policy(field(handler, "access"), {});
    if (!policy.allows(*actor->principal, unit()))
        return error(422);
    V draw;
    if (has(handler, "invalid"))
        draw = apply(field(handler, "invalid"), field(input, "body"), site);
    else if (has(handler, "draw"))
        draw = apply(field(handler, "draw"), merge_fields(input, {{"body", unit()}}), site);
    else
        return error(422);
    return render(handler, endpoint.screen, input, draw, actor, issues, site);
}
} // namespace
Response page(const Endpoint& endpoint, Delivery& delivery, const V& input,
              const std::shared_ptr<auth::Binding>& actor, Site site) {
    if (endpoint.kind == "submit") {
        auto validation = apply(endpoint.validation, field(input, "body"), site);
        if (has(validation, "invalid")) {
            delivery.trace("invalid");
            return invalid_form(endpoint, input, field(validation, "invalid"), actor, site);
        }
        expect(has(validation, "valid"), 500);
    }
    delivery.trace("handler");
    auto work = apply(endpoint.action, input, site);
    expect((work.kind == Kind::request) == endpoint.effect, 500);
    auto result = await_reply(work, site);
    if (endpoint.kind == "submit") {
        if (has(result, "invalid"))
            return invalid_form(endpoint, input, field(result, "invalid"), actor, site);
        auto reply = response(result);
        expect(reply.status == 303 || reply.status >= 400, 500);
        return reply;
    }
    return render(endpoint.options, endpoint.screen, input, result, actor, {}, site);
}
} // namespace hap::rt::lib::http
