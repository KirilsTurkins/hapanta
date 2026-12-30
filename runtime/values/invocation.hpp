#pragma once

#include "values/space.hpp"

namespace hap::rt::transient {
// The selector checks arity, arguments and the depth limit before
// entering a pure equation. Consecutive independent cells can share
// that entry while retaining their own budget and scratch marks.
class PureCall {
    Space& space;
    Word outer;

  public:
    PureCall(Space& s, Word verb) : space(s), outer(s.self) {
        space.self = verb;
        ++space.depth;
    }
    PureCall(const PureCall&) = delete;
    PureCall& operator=(const PureCall&) = delete;
    ~PureCall() {
        --space.depth;
        space.self = outer;
    }
    Word run(Method method, Word env, Word a, Word b) const {
        const auto mark = space.cursor;
        const auto handles = arena.values.size();
        auto answer = space.finish(method(env, a, b, &space), mark);
        // Borrowed results and scratch views can refer to child handles.
        // On a decline there is no such result to keep for the caller.
        if (!answer)
            arena.values.rewind(handles);
        return answer;
    }
};
} // namespace hap::rt::transient
