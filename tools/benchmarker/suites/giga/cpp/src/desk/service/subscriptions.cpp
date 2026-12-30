#include "subscriptions.hpp"
#include "../domain/failure.hpp"

namespace desk {
bool Subscriptions::put(const User& user, const Watch& rule) {
    Key key{user.tenant, user.id, rule.id};
    if (rules.size() >= limit && !rules.contains(key))
        throw Failure::watch_limit;
    return rules.insert_or_assign(key, rule).second;
}

Watch Subscriptions::lookup(const User& user, int id, bool remove) {
    auto it = rules.find({user.tenant, user.id, id});
    if (it == rules.end())
        throw Failure::missing;
    Watch rule = it->second;
    if (remove)
        rules.erase(it);
    return rule;
}

std::vector<int> Subscriptions::matching(const User& user, const Filter& event) const {
    std::vector<int> ids;
    for (const auto& [key, rule] : rules) {
        auto [tenant, agent, id] = key;
        if (tenant == user.tenant && agent == user.id && rule.matches(event))
            ids.push_back(id);
    }
    return ids;
}
} // namespace desk
