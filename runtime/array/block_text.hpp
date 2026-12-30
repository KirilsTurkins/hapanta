#pragma once

#include "common/text_blocks.hpp"
#include "core/algorithm.hpp"

#include <cstring>
#include <string>

namespace hap::rt {
// A verified cell kernel produces ASCII for every possible input.
// Its final partial cell uses the same template, trim count and suffix
// whether the destination is scratch space or an owned text buffer.
class EncodedBlocks {
    ByteShape shape;
    size_t count, rest;
    const uint8_t* row;
    size_t retained, suffix;

  public:
    EncodedBlocks(size_t n, ByteShape dimensions, const char* table)
        : shape(dimensions), count(n / shape.input), rest(n % shape.input),
          row(reinterpret_cast<const uint8_t*>(TextBlocks{shape}.row(table, rest))),
          retained(rest ? shape.output - row[shape.input] : 0), suffix(row[shape.input + 1]) {}
    size_t size(size_t limit) const {
        const auto extra = retained + suffix;
        if (extra > limit || count > (limit - extra) / shape.output)
            return std::string::npos;
        return count * shape.output + extra;
    }
    bool write(const uint8_t* src, uint8_t* dst, ByteKernel kernel) const {
        if (count && kernel(src, dst, count))
            return false;
        if (!rest)
            return true;
        const auto k = shape.input;
        uint8_t last[8], result[64];
        std::memcpy(last, src + k * count, rest);
        std::memcpy(last + rest, row + rest, k - rest);
        if (kernel(last, result, 1))
            return false;
        auto tail = dst + count * shape.output;
        std::memcpy(tail, result, retained);
        std::memcpy(tail + retained, row + k + 2, suffix);
        return true;
    }
};
} // namespace hap::rt
