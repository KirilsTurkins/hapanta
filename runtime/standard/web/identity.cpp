#include "standard/web/identity.hpp"
#include "standard/data/exports.hpp"
#include "common/development.hpp"
#include "standard/security/grant.hpp"
#include "standard/security/security.hpp"
#include "standard/data/unicode.hpp"
#ifdef _WIN32
#include "standard/desktop/windows.hpp"
#endif

#include <filesystem>

namespace hap::rt::lib::auth {
namespace {
using namespace std::chrono;
std::string session_id(const http::Headers& headers) {
    const auto value = headers.one("cookie");
    std::string_view cookies(value);
    std::string id;
    while (!cookies.empty()) {
        auto end = cookies.find(';');
        auto part = cookies.substr(0, end);
        while (part.starts_with(" "))
            part.remove_prefix(1);
        if (part.starts_with("__Host-hapanta=")) {
            http::expect(id.empty());
            part.remove_prefix(std::string_view("__Host-hapanta=").size());
            http::expect(part.size() == 64 && part.find_first_not_of("0123456789abcdef") == part.npos);
            id = part;
        }
        if (end == cookies.npos)
            break;
        cookies.remove_prefix(end + 1);
    }
    return id;
}
bool constant_match(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    unsigned diff = 0;
    for (size_t i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned>(a[i] ^ b[i]);
    return diff == 0;
}
std::shared_ptr<Binding> as_binding(const V& arg) {
    if (arg.kind != Kind::opaque || !arg.scalar() || arg.form)
        return {};
    return std::dynamic_pointer_cast<Binding>(arg.get<Resource>());
}
} // namespace
// The browser binds this sign-in to its one-use form token. A native peer
// binds its proof to one method and target and never receives a session.
std::string Authority::challenge(std::string purpose) {
    auto now = Monotonic::now();
    auto code = random_hex(16);
    std::lock_guard lock(guard);
    std::erase_if(pending, [&](auto& p) { return p.second.expires <= now; });
    http::expect(pending.size() < 128, 429);
    auto signal = development::challenge(instance, code);
    pending.emplace(code, Approval{std::move(signal), std::move(purpose), now + minutes(2)});
    return code;
}
std::shared_ptr<Principal> Authority::consume_approval(const std::string& code, const std::string& purpose) {
    {
        std::lock_guard lock(guard);
        auto it = pending.find(code);
        if (it == pending.end() || it->second.purpose != purpose)
            return {};
        auto approval = std::move(it->second);
        pending.erase(it);
        if (approval.expires <= Monotonic::now() || !development::approved(approval.signal))
            return {};
    }
#ifdef _WIN32
    return account_user(profile, narrow(development::current_sid()));
#else
    auto id = development::current_sid();
    return account_user(profile, std::string(id.begin(), id.end()));
#endif
}
void Authority::check() const {
    if (life)
        life->check();
}
std::shared_ptr<Principal> Authority::get(std::string_view key) {
    check();
    std::shared_ptr<Principal> user;
    {
        std::lock_guard lock(guard);
        auto it = sessions.find(std::string(key));
        if (it == sessions.end())
            return {};
        if (it->second.expires <= Monotonic::now()) {
            sessions.erase(it);
            return {};
        }
        user = it->second.principal;
    }
    if (fixture || !user->signed_in)
        return user;
    auto fresh = account_user(profile, user->sid);
    if (fresh && fresh->tenant == user->tenant && fresh->subject == user->subject)
        return fresh;
    revoke(std::string(key));
    return {};
}
std::string Authority::issue(std::string_view previous, std::shared_ptr<Principal> user) {
    check();
    if (user->fixture != fixture && user->signed_in)
        throw net::Error("identityUnavailable");
    auto now = Monotonic::now();
    auto key = random_hex(32);
    std::lock_guard lock(guard);
    std::erase_if(sessions, [&](auto& p) { return p.second.expires <= now; });
    if (!previous.empty())
        sessions.erase(std::string(previous));
    if (sessions.size() >= 4096)
        throw net::Error("sessionLimit");
    sessions.emplace(key, Session{user, user->sid, now + (user->signed_in ? minutes(30) : minutes(5)), {}});
    return key;
}
bool Authority::revoke(const std::string& id) {
    check();
    std::lock_guard lock(guard);
    return sessions.erase(id) == 1;
}
std::string Authority::token(const std::string& id, const std::string& target) {
    auto code = random_hex(32);
    std::lock_guard lock(guard);
    auto it = sessions.find(id);
    if (it == sessions.end() || it->second.expires <= Monotonic::now())
        throw http::Reject(403);
    auto& tokens = it->second.tokens;
    if (tokens.size() >= 64)
        tokens.erase(tokens.begin());
    tokens.emplace(code, target);
    return code;
}
bool Authority::consume(const std::string& id, const std::string& target, const std::string& token) {
    if (token.size() != 64)
        return false;
    std::lock_guard lock(guard);
    auto it = sessions.find(id);
    if (it == sessions.end() || it->second.expires <= Monotonic::now())
        return false;
    auto& tokens = it->second.tokens;
    for (auto p = tokens.begin(); p != tokens.end(); ++p) {
        if (p->second == target && constant_match(p->first, token)) {
            tokens.erase(p);
            return true;
        }
    }
    return false;
}
std::string Binding::token(const std::string& target) {
    life->check();
    if (id.empty()) {
        id = authority->issue({}, principal);
        changed = true;
    }
    return authority->token(id, target);
}
bool Binding::verify(const std::string& target, const std::string& value) const {
    life->check();
    return !id.empty() && authority->consume(id, target, value);
}
void Binding::finish(http::Response& response) const {
    if (!changed)
        return;
    auto cookie = "__Host-hapanta=" + id + "; Path=/; Secure; HttpOnly; SameSite=Strict";
    if (id.empty())
        cookie += "; Max-Age=0";
    response.headers.add("set-cookie", cookie);
}
bool Binding::active() const {
    if (!life || !life->live || !principal)
        return false;
    if (!principal->signed_in)
        return true;
    if (!authority)
        return false;
    if (id.empty() && authority->fixture)
        return true;
    // A project peer proves its identity per request. A long-lived
    // stream must also observe later revocation of that local account.
    auto fresh = id.empty() ? account_user(authority->profile, principal->sid) : authority->get(id);
    if (!fresh || fresh->tenant != principal->tenant || fresh->subject != principal->subject ||
        fresh->permissions.size() != principal->permissions.size())
        return false;
    for (auto& grant : fresh->permissions)
        if (!permitted(*principal, grant))
            return false;
    return true;
}
std::shared_ptr<Binding> authorize(const std::shared_ptr<Authority>& auth, http::Delivery& delivery,
                                   const Borrow& scope) {
    auto result = std::make_shared<Binding>();
    result->life = scope.life;
    result->authority = auth;
    if (auth) {
        http::expect(auth->fixture == delivery.fixture(), 503);
        result->id = session_id(delivery.request.headers);
        try {
            auto& message = delivery.request;
            if (message.headers.contains("x-hapanta-local-approval")) {
                http::expect(!auth->instance.empty() && !message.headers.contains("cookie") &&
                                 !message.headers.contains("origin") &&
                                 !message.path.starts_with("/_hapanta/"),
                             403);
                auto code = message.headers.one("x-hapanta-local-approval");
                result->principal =
                    auth->consume_approval(code, "peer " + message.method + " " + message.path);
                http::expect(bool(result->principal), 401);
                std::erase_if(message.headers.pairs,
                              [](const auto& pair) { return pair.first == "x-hapanta-local-approval"; });
            } else if (!result->id.empty()) {
                result->principal = auth->get(result->id);
                if (!result->principal) {
                    result->id.clear();
                    result->changed = true;
                }
            } else if (auth->fixture && delivery.user)
                result->principal = delivery.user;
        } catch (const net::Error&) {
            throw http::Reject(503);
        }
    }
    if (!result->principal)
        result->principal = std::make_shared<Principal>();
    delivery.user = result->principal;
    return result;
}
std::shared_ptr<Principal> fixture_user(const V& spec) {
    auto user = std::make_shared<Principal>();
    user->fixture = true;
    user->signed_in = boolean(option(spec, "signedIn", flag(has(spec, "subject") || has(spec, "grants"))));
    user->tenant = string(option(spec, "tenant", text("fixture")));
    user->subject = string(option(spec, "subject", text("tester")));
    if (has(spec, "grants"))
        user->permissions = items(field(spec, "grants"));
    return user;
}
V credentials(const std::shared_ptr<Authority>& auth, const Fixture& scope, const V& spec) {
    auto binding = std::make_shared<Binding>();
    binding->life = scope.life;
    binding->authority = auth;
    binding->principal = std::make_shared<Principal>();
    auto proof = std::make_shared<Proof>();
    proof->binding = binding;
    proof->principal = fixture_user(spec);
    proof->principal->signed_in = true;
    proof->expires = Monotonic::now() + seconds(30);
    return record({{"identity", resource(auth)}, {"proof", resource(proof)}});
}
V sign_in(const std::shared_ptr<Authority>& auth, const V& arg) {
    auth->check();
    if (arg.kind != Kind::opaque || !arg.scalar() || arg.form)
        return outcome("refused");
    auto proof = std::dynamic_pointer_cast<Proof>(arg.get<Resource>());
    if (!proof || !proof->binding || proof->binding->authority != auth ||
        proof->expires <= Monotonic::now() || proof->used.exchange(true))
        return outcome("refused");
    auto binding = proof->binding;
    if (!binding->life->live || !proof->principal || !proof->principal->signed_in)
        return outcome("refused");
    try {
        binding->id = auth->issue(binding->id, proof->principal);
        binding->principal = proof->principal;
        binding->changed = true;
        return tag("session", resource(binding));
    } catch (const net::Error&) {
        return outcome("unavailable");
    }
}
} // namespace hap::rt::lib::auth
namespace hap::rt::lib {
HAP_GRANT(identity) {
    auto provider = std::make_shared<auth::Authority>();
    std::string_view profile(value);
    if (profile.starts_with("development:")) {
        profile.remove_prefix(12);
        require(development::file_path(profile).is_absolute(), "expected absolute project profile");
        provider->instance = random_hex(16);
    }
    provider->profile = profile;
    (void)auth::account_user(provider->profile, {});
    return resource(provider);
}
HAP_STD(auth,Current) {
    auto owner = handle<auth::Authority>(a);
    auto binding = auth::as_binding(b);
    if (!binding || owner != binding->authority)
        return outcome("anonymous");
    try {
        if (!binding->active() || !binding->principal->signed_in)
            return outcome("anonymous");
        auto& user = *binding->principal;
        return tag("signedIn", record({{"tenant", text(user.tenant)}, {"subject", text(user.subject)}}));
    } catch (const net::Error&) {
        return outcome("unavailable");
    }
}
HAP_STD(auth,SignIn) {
    return auth::sign_in(handle<auth::Authority>(a), b);
}
HAP_STD(auth,SignOut) {
    auto auth = handle<auth::Authority>(a);
    auto binding = auth::as_binding(b);
    if (!binding || auth != binding->authority || !binding->life->live || binding->id.empty())
        return outcome("unavailable");
    if (!auth->revoke(binding->id))
        return outcome("unavailable");
    binding->id.clear();
    binding->principal = std::make_shared<Principal>();
    binding->changed = true;
    return outcome("signedOut");
}
} // namespace hap::rt::lib
