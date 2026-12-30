#pragma once

#include <cstdint>

namespace hap {
// Bracket bounds and take/drop counts have distinct type rules. Preserve
// the order of the two counts, including the sign of each one.
enum class SliceOp : uint8_t { none, range, take, drop };
struct ByteWindow {
    SliceOp first{}, second{};
    bool from_text = false;
    bool to_text = false;

    constexpr uint64_t encode() const {
        return uint64_t(first) | (uint64_t(second) << 2) | (uint64_t(from_text) << 4) |
               (uint64_t(to_text) << 5);
    }
    static constexpr ByteWindow read(uint64_t code) {
        return {static_cast<SliceOp>(code & 3), static_cast<SliceOp>((code >> 2) & 3), bool(code & 16),
                bool(code & 32)};
    }
};

// A slice width is implicit in its known, nonempty byte literal.
// Only a count clamped to the source length allows a short input.
struct ByteMatch {
    bool text = false;
    bool suffix = false;
    bool clamped = false;
    bool different = false;
    constexpr uint64_t encode() const {
        return uint64_t(text) | (uint64_t(suffix) << 1) | (uint64_t(clamped) << 2) |
               (uint64_t(different) << 3);
    }
    static constexpr ByteMatch read(uint64_t code) {
        return {bool(code & 1), bool(code & 2), bool(code & 4), bool(code & 8)};
    }
};

// Both range offsets and the comparison fit the sixth helper word.
// Wider offsets stay on the ordinary cut and identity path.
struct PartMatch {
    int64_t left, right;
    bool different;
    static constexpr int64_t limit = int64_t{1} << 30;
    constexpr bool valid() const {
        return -limit <= left && left < limit && -limit <= right && right < limit;
    }
    constexpr uint64_t encode() const {
        const auto pack = [](int64_t n) { return uint64_t(n) & 0x7fffffffu; };
        return pack(left) | (pack(right) << 32) | (uint64_t(different) << 31);
    }
    static constexpr PartMatch read(uint64_t code) {
        const auto unpack = [](uint64_t n) { return int64_t((n & 0x7fffffffu) ^ limit) - limit; };
        return {unpack(code), unpack(code >> 32), bool(code & (uint64_t{1} << 31))};
    }
};
} // namespace hap
