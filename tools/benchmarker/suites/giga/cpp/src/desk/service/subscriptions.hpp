#pragma once
#include "../domain/identity.hpp"
#include "../domain/watches/watch.hpp"
#include <cstddef>
#include <map>
#include <tuple>
#include <vector>

namespace desk {
class Subscriptions {
    using Key = std::tuple<int, int, int>;
    const std::size_t limit;
    std::map<Key, Watch> rules;

  public:
    explicit Subscriptions(std::size_t capacity) : limit(capacity) {}
    bool put(const User& user, const Watch& rule);
    Watch lookup(const User& user, int id, bool remove);
    std::vector<int> matching(const User& user, const Filter& event) const;
};
} // namespace desk
