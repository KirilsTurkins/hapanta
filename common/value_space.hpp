#pragma once

#include "common/value_word.hpp"

#include <cstddef>
#include <type_traits>

// The ordinary dispatcher and generated entry check the same limit.
namespace hap::rt {
inline constexpr unsigned call_depth_limit = 192;

namespace transient {
// Fixed fields visible to the x64 entry. Allocation and publication
// stay in the runtime. Generated accesses use offsetof on this type.
struct Checkpoint;
struct SpaceState {
    static constexpr size_t capacity = 128 * 1024;
    static constexpr size_t span_limit = 32 * 1024;
    std::byte* bytes;
    Checkpoint* checkpoint;
    size_t cursor, start;
    unsigned depth, calls_left;
    Word self;
    bool may_forward, scheduled, saved;
    const size_t* handles;
};
static_assert(std::is_standard_layout_v<SpaceState>);

// Private to one generated invocation. A nested call sharing the same
// scratch space has its own mark and its own checked equation.
struct TailState {
    size_t mark;
    Word self;
    bool dyad;
};
static_assert(std::is_standard_layout_v<TailState>);
} // namespace transient
} // namespace hap::rt
