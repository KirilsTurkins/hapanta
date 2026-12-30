#pragma once
#include "common/loop.hpp"
#include "ir/digit_groups.hpp"
#include "ir/queues.hpp"
#include <array>

namespace hap::ir {
// A scalar observation with a mathematical bound on every
// intermediate. The source extent is never greater than INT32_MAX.
struct Aggregate {
    enum class Kind {
        weights,
        digits,
        packets,
        prefix,
        rise,
        indexed,
        grouped_max,
        key_ranges,
        ranked,
        permuted,
        reindexed,
        periodic,
        transpose,
        marks,
        shifts,
        neighbors,
        block_mean,
        integral_product,
        joint,
        queues
    };
    Kind kind;
    std::array<uint8_t, 256> weights{};
    unsigned bias = 0, base = 0, width = 0;
    unsigned memory = 0;
    DigitGroups groups{};
    Queues fifo{};
    bool uses_memory() const {
        return kind == Kind::neighbors || kind == Kind::ranked || kind == Kind::permuted ||
               kind == Kind::grouped_max || kind == Kind::key_ranges || kind == Kind::reindexed ||
               kind == Kind::joint || kind == Kind::queues;
    }
    bool extended() const {
        return kind == Kind::block_mean || kind == Kind::shifts || kind == Kind::neighbors ||
               kind == Kind::marks || kind == Kind::ranked || kind == Kind::permuted ||
               kind == Kind::grouped_max || kind == Kind::key_ranges || kind == Kind::reindexed ||
               kind == Kind::indexed || kind == Kind::joint || kind == Kind::queues;
    }
    bool valid(loop::Element element) const {
        switch (kind) {
        case Kind::queues:
            return element == loop::Element::u8 && fifo.valid();
        case Kind::joint:
            return element == loop::Element::u8 && groups.valid();
        case Kind::block_mean:
            return element == loop::Element::u8 && bias <= 255;
        case Kind::marks:
            return element == loop::Element::u8;
        case Kind::shifts:
            return element == loop::Element::i32 && width >= 1 && width <= 65536 && bias < width;
        case Kind::neighbors:
            return element == loop::Element::i32 && width >= 1 && width <= 64;
        case Kind::integral_product:
            return element == loop::Element::f64;
        case Kind::prefix:
        case Kind::rise:
        case Kind::indexed:
        case Kind::reindexed:
        case Kind::grouped_max:
            return element == loop::Element::i32;
        case Kind::key_ranges:
            return element == loop::Element::i32 && width > 0 && width <= 65536;
        case Kind::ranked:
        case Kind::permuted:
            return element == loop::Element::i32 && width >= 1 && width <= 256 && bias <= 256 && base <= 1;
        case Kind::periodic:
        case Kind::transpose:
            return element == loop::Element::i32 && width >= 1 && width <= 256 && bias <= 256;
        case Kind::weights:
            return element == loop::Element::u8;
        case Kind::packets:
            return element == loop::Element::i32 && width && width <= INT32_MAX;
        case Kind::digits: {
            if (element != loop::Element::u8 || base < 2 || base > 36 || !width || width > 30 ||
                bias > 256 - base)
                return false;
            uint64_t power = 1;
            for (unsigned i = 0; i < width; ++i)
                if ((power *= base) > uint64_t(INT32_MAX) + 1)
                    return false;
            return true;
        }
        }
        return false;
    }
    const char* name() const {
        switch (kind) {
        case Kind::queues:
            return "ordered FIFO consumption";
        case Kind::joint:
            return "joint count and sum histogram";
        case Kind::block_mean:
            return "tiled block mean";
        case Kind::marks:
            return "odd multiple elimination";
        case Kind::shifts:
            return "descending shifted maximum";
        case Kind::neighbors:
            return "simultaneous min-plus steps";
        case Kind::integral_product:
            return "integral product bound";
        case Kind::prefix:
            return "prefix threshold count";
        case Kind::rise:
            return "largest prefix rise";
        case Kind::indexed:
            return "checked indexed sum";
        case Kind::grouped_max:
            return "maximum of bucket sums";
        case Kind::key_ranges:
            return "dense prefix over sorted keys";
        case Kind::ranked:
            return base ? "two ordered runs with periodic weights" : "frequency order with periodic weights";
        case Kind::permuted:
            return "compact permuted output with periodic weights";
        case Kind::reindexed:
            return "checked indexed sum after permutation";
        case Kind::periodic:
            return "periodic weighted sum";
        case Kind::transpose:
            return "transposed weighted sum";
        case Kind::weights:
            return "byte weight sum";
        case Kind::digits:
            return "positional digit sum";
        case Kind::packets:
            return "bounded run count";
        }
        return "";
    }
};
} // namespace hap::ir
