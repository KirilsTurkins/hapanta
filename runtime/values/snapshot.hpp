#pragma once

#include "values/space.hpp"

namespace hap::rt::transient {
// Private state must outlive the region in which it was computed.
// Keep small scalars by value and own the data behind each other field.
// Only the owner of the guarded transition can access this snapshot.
class Snapshot {
    static constexpr size_t field_limit = 8;
    struct Window {
        uint32_t first = 0, length = 0; // zero length uses the whole owner
    };
    struct Member {
        std::string name;
        Word immediate;
        V value;
        Window window{};
        V owned() const;
        Word lend(Space& space) const;
        bool narrow(Word prior, Word next, Window& result) const;
    };
    V durable;
    Word scalar = 0;
    std::vector<Member> fields;
    bool reuse(const Node& next, Word prior);

  public:
    explicit Snapshot(V seed) : durable(std::move(seed)) {}
    const V& owned();
    Word lend(Space& space) const;
    void replace(V value);
    // prior is the unmodified result of lend() for this same step.
    void replace(Word value, Word prior);
};
} // namespace hap::rt::transient
