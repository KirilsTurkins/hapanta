#pragma once
#include "standard/data/library.hpp"

namespace hap::rt::lib {
// The in-memory grant can be linked without either SQL adapter. The
// durable grant contributes its own engine only when selected at launch.
struct KeyJournal : Opaque {
    virtual V read(const V& key) = 0;
    virtual V exchange(const V& edit) = 0;
};

inline bool missing_revision(const V& token) {
    return has(token, "absent") && identical(token, outcome("absent"));
}
} // namespace hap::rt::lib
