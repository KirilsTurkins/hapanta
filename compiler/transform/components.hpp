#pragma once

#include "ir/program.hpp"
#include <numeric>

namespace hap::transform {
// Connected expressions must agree on their representation. An escape
// anywhere (a return, a capture, an unknown call, another axis) rejects
// the whole component, even when the escape precedes a later merge.
class Components {
    using Id = ir::Id;
    std::vector<Id> parent;
    struct Facts {
        bool escapes = false, consumed = false;
    };
    std::vector<Facts> facts;

  public:
    explicit Components(size_t n) : parent(n), facts(n) {
        std::iota(parent.begin(), parent.end(), 0u);
    }
    Id root(Id i) {
        while (parent[i] != i) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    }
    void join(Id a, Id b) {
        a = root(a);
        b = root(b);
        if (!a || !b || a == b)
            return;
        parent[b] = a;
        facts[a].escapes |= facts[b].escapes;
        facts[a].consumed |= facts[b].consumed;
    }
    void escape(Id i) {
        facts[root(i)].escapes = true;
    }
    void consume(Id i) {
        facts[root(i)].consumed = true;
    }
    bool ready(Id i) {
        const auto& f = facts[root(i)];
        return f.consumed && !f.escapes;
    }
};
} // namespace hap::transform
