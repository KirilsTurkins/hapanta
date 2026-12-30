#pragma once
#include "standard/web/server.hpp"

#include <unordered_map>

namespace hap::rt::lib::auth {
struct Session {
    std::shared_ptr<Principal> principal;
    std::string sid;
    Monotonic::time_point expires;
    std::map<std::string, std::string> tokens;
};
struct Approval {
    std::shared_ptr<void> signal;
    std::string purpose;
    Monotonic::time_point expires;
};
struct Authority final : Opaque {
    std::mutex guard;
    std::string profile, instance;
    std::map<std::string, Approval> pending;
    std::string challenge(std::string purpose);
    std::shared_ptr<Principal> consume_approval(const std::string& code, const std::string& purpose);
    std::unordered_map<std::string, Session> sessions;
    Monotonic::time_point throttle{};
    unsigned attempts = 0;
    bool fixture = false;
    std::shared_ptr<Lease> life;
    std::shared_ptr<Principal> get(std::string_view key);
    std::string issue(std::string_view previous, std::shared_ptr<Principal> user);
    bool revoke(const std::string& id);
    std::string token(const std::string& id, const std::string& target);
    bool consume(const std::string& id, const std::string& target, const std::string& token);
    void check() const;
};
struct Binding final : Opaque {
    std::shared_ptr<Lease> life;
    std::shared_ptr<Authority> authority;
    std::shared_ptr<Principal> principal;
    std::string id;
    bool changed = false;
    std::string token(const std::string& target);
    bool verify(const std::string& target, const std::string& token) const;
    void finish(http::Response& response) const;
    bool active() const;
};
struct Proof final : Opaque {
    std::shared_ptr<Binding> binding;
    std::shared_ptr<Principal> principal;
    Monotonic::time_point expires;
    std::atomic<bool> used{};
};
struct Policy {
    enum class Kind { open, authenticated, grant, resource, all, any };
    Kind kind = Kind::open;
    std::string right, field, fixed;
    std::vector<Policy> children;
    bool protected_route() const {
        return kind != Kind::open;
    }
    bool allows(const Principal& actor, const V& path) const;
    explicit Policy(const V& data, const std::set<std::string>& params, size_t depth = 0);
};
std::shared_ptr<Binding> authorize(const std::shared_ptr<Authority>& auth, http::Delivery& delivery,
                                   const Borrow& scope);
std::optional<http::Response> account(http::Delivery& request, const std::shared_ptr<Binding>& binding,
                                      Site site);
std::shared_ptr<Principal> account_user(const std::string& profile, const std::string& sid);
V sign_in(const std::shared_ptr<Authority>& auth, const V& proof);
std::shared_ptr<Principal> fixture_user(const V& spec);
V credentials(const std::shared_ptr<Authority>& auth, const Fixture& scope, const V& spec);
} // namespace hap::rt::lib::auth
