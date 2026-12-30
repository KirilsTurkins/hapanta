#include "standard/web/identity.hpp"

namespace hap::rt::lib::auth {
Policy::Policy(const V& arg, const std::set<std::string>& params, size_t depth) {
    auto data = unbox(arg);
    require(depth < 16 && !data.form && data.kind == hap::rt::Kind::record && data.scalar(),
            "expected an explicit access policy");
    auto n = data.get<Fields>().size();
    if (has(data, "public") && n == 1) {
        require(hap::rt::field(data, "public").kind == hap::rt::Kind::unit, "invalid public policy");
        return;
    }
    if (has(data, "signedIn") && n == 1) {
        require(hap::rt::field(data, "signedIn").kind == hap::rt::Kind::unit, "invalid identity policy");
        kind = Kind::authenticated;
        return;
    }
    if (n == 1 && (has(data, "all") || has(data, "any"))) {
        kind = has(data, "all") ? Kind::all : Kind::any;
        auto group = items(hap::rt::field(data, kind == Kind::all ? "all" : "any"));
        require(!group.empty() && group.size() <= 64, "empty or excessive policy group");
        for (auto& item : group)
            children.emplace_back(item, params, depth + 1);
        return;
    }
    if (n == 2 && has(data, "resource") && has(data, "right")) {
        kind = Kind::resource;
        auto path = selector(hap::rt::field(data, "resource"));
        require(path.starts_with("path.") && params.contains(path.substr(5)), "unbound policy selector");
        field = path.substr(5);
        right = string(hap::rt::field(data, "right"));
    } else if (n == 2 && has(data, "fixed") && has(data, "right")) {
        kind = Kind::resource;
        fixed = string(hap::rt::field(data, "fixed"));
        require(!fixed.empty() && fixed.size() <= 512, "invalid resource identifier");
        right = string(hap::rt::field(data, "right"));
    } else {
        require(n == 1 && has(data, "require"), "invalid access policy");
        kind = Kind::grant;
        right = string(hap::rt::field(data, "require"));
    }
    require(!right.empty() && right.size() <= 96 &&
                right.find_first_not_of(
                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") == right.npos,
            "invalid right");
}
bool Policy::allows(const Principal& actor, const V& path) const {
    switch (kind) {
    case Kind::open:
        return true;
    case Kind::authenticated:
        return actor.signed_in;
    case Kind::grant:
        return actor.signed_in && permitted(actor, text(right));
    case Kind::resource: {
        if (!actor.signed_in || actor.tenant.empty())
            return false;
        auto key = fixed.empty() ? hap::rt::field(path, field) : text(fixed);
        V grant = record({{"right", text(right)}, {"resource", key}});
        return permitted(actor, grant) || permitted(actor, text(right + "@" + escape(show(key))));
    }
    case Kind::all:
        return std::all_of(children.begin(), children.end(), [&](auto& p) { return p.allows(actor, path); });
    case Kind::any:
        return std::any_of(children.begin(), children.end(), [&](auto& p) { return p.allows(actor, path); });
    }
    return false;
}
} // namespace hap::rt::lib::auth
