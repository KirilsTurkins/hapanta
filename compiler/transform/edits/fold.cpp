#include "transform/edits/domain.hpp"

namespace hap::transform::edits {
bool Analysis::decide(V test) {
    if (is(test, Kind::flag))
        return test->n != 0;
    require(stepping && is(test, Kind::condition));
    if (cursor < path.size())
        return path[cursor++];
    Question q;
    auto x = test->parent;
    if (is(x, Kind::lookup)) {
        q.branch.kind = Test::below;
        q.branch.version = x->parent->version;
        q.branch.a = unsigned(x->n);
        q.branch.b = unsigned(test->n);
    } else if (is(x, Kind::load)) {
        q.branch.kind = Test::equal;
        q.branch.a = unsigned(x->n);
        q.branch.b = unsigned(test->n);
    } else {
        require(is(x, Kind::remainder));
        q.periodic = true;
    }
    throw q;
}

V Analysis::predicate(std::string_view op, V x, V y) {
    if (op == "hp_not")
        return make(Kind::flag, !decide(y));
    if (op == "hp_and" || op == "hp_or") {
        const bool both = op == "hp_and";
        if (is(y, Kind::flag))
            std::swap(x, y);
        require((is(y, Kind::flag) || is(y, Kind::condition)) &&
                (is(x, Kind::flag) || is(x, Kind::condition)));
        return decide(x) == both ? y : make(Kind::flag, !both);
    }
    if (op == "hp_lt" && is(x, Kind::lookup) && is(y, Kind::load))
        return make(Kind::condition, y->n, 0, x);
    if (op == "hp_equal" || op == "hp_ne") {
        if (is(x, Kind::number))
            std::swap(x, y);
        require(is(y, Kind::number) &&
                ((is(x, Kind::load) && y->n >= 0 && y->n <= 255) || is(x, Kind::remainder)));
        auto cmp = make(Kind::condition, y->n, 0, x);
        return op == "hp_equal" ? cmp : make(Kind::flag, !decide(cmp));
    }
    throw Decline{};
}

void Analysis::observe(V initial, V next, Decision& leaf, bool& words, bool& byte) const {
    if (initial == seed) {
        require(!words && is(next, Kind::buffer));
        words = true;
        leaf.version = next->version;
    } else if (initial == trace) {
        require(!byte && is(next, Kind::append) && next->parent == trace);
        byte = true;
        leaf.a = unsigned(next->n);
    } else {
        require(is(initial, Kind::record) && is(next, Kind::record) &&
                initial->fields.size() == next->fields.size());
        for (const auto& [key, v] : initial->fields)
            observe(v, next->get(key), leaf, words, byte);
    }
}

unsigned Analysis::branch(Decision candidate) {
    auto it = std::ranges::find(plan.branches, candidate);
    const auto index = unsigned(it - plan.branches.begin());
    require(index < 128);
    if (it == plan.branches.end())
        plan.branches.push_back(std::move(candidate));
    return index;
}

// A finite decision diagram over one iteration. Re-entering the
// equations at a split preserves source order, including all earlier
// guards. No dynamic execution or user code runs during compilation.
unsigned Analysis::explore(V step, V initial, V point) {
    require(++attempts <= 256 && path.size() <= 32);
    auto mark = facts.size();
    cursor = 0;
    nesting = 0;
    packings.clear();
    try {
        auto result = call(step, initial, point);
        Decision leaf;
        bool words = false, byte = false;
        observe(initial, result, leaf, words, byte);
        require(words && byte && cursor == path.size());
        // A version serialized in the middle must be visited by the
        // emitted path. A range check at each edit proves it packable.
        for (auto& version : packings)
            require(version.size() <= leaf.version.size() &&
                    std::equal(version.begin(), version.end(), leaf.version.begin()));
        facts.resize(mark);
        return branch(std::move(leaf));
    } catch (const Question& q) {
        facts.resize(mark);
        auto test = q.branch;
        path.push_back(true);
        test.yes = explore(step, initial, point);
        path.back() = false;
        test.no = explore(step, initial, point);
        path.pop_back();
        // Equality of complete outcomes removes a periodic round trip
        // through an equivalent digit representation. A visible change
        // on only one arm must keep the original loop.
        if (test.yes == test.no)
            return test.yes;
        require(!q.periodic);
        return branch(std::move(test));
    }
}
V Analysis::fold(V initial, V range, V step) {
    require(!finished && !stepping && !nesting && is(range, Kind::position) && initial && trace && seed &&
            range->d > 0 && plan.count.valid() && plan.source.valid());
    plan.first = unsigned(range->n);
    plan.stride = unsigned(range->d);
    // A closure may capture the original seed. Give the loop-carried
    // values fresh identities so those captures can never be mistaken
    // for the previous iteration's state. Refresh again at loop exit.
    auto renew = [&](V initial_value) {
        auto next_seed = make(Kind::buffer), next_trace = make(Kind::trace);
        auto substitute = [&](auto& self, V x, unsigned depth) -> V {
            require(depth < 32);
            if (x == seed)
                return next_seed;
            if (x == trace)
                return next_trace;
            require(is(x, Kind::record));
            auto rec = make(Kind::record);
            for (const auto& [key, v] : x->fields)
                rec->fields.emplace(key, self(self, v, depth + 1));
            return rec;
        };
        auto result = substitute(substitute, initial_value, 0);
        seed->kind = trace->kind = Kind::previous;
        seed = next_seed;
        trace = next_trace;
        return result;
    };
    initial = renew(initial);
    stepping = true;
    unsigned root = explore(step, initial, make(Kind::row));
    require(root + 1 == plan.branches.size());
    stepping = false;
    finished = true;
    return renew(initial);
}
} // namespace hap::transform::edits
