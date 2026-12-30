#pragma once

#include "common/byte_shape.hpp"

#include <string_view>

namespace hap {
// For an input of k*q+r bytes, each row describes the final partial
// cell. Its first k bytes give a template (the first r bytes are
// overwritten). Two counts and at most m bytes describe what to trim
// from the m output fields and which literal suffix to add.
struct TextBlocks {
    ByteShape shape;
    size_t stride() const {
        return shape.input + 2 + shape.output;
    }
    size_t size() const {
        return shape.input * stride();
    }
    const char* row(const char* table, size_t remainder) const {
        return table + stride() * remainder;
    }
    bool valid(std::string_view table) const {
        if (shape.mode != ByteMode::fields || shape.input < 1 || shape.input > 8 || shape.output < 1 ||
            shape.output > 64 || table.size() != size())
            return false;
        for (size_t r = 0; r < shape.input; ++r) {
            auto info = reinterpret_cast<const uint8_t*>(row(table.data(), r)) + shape.input;
            if (info[0] > shape.output || info[1] > shape.output || (!r && (info[0] || info[1])))
                return false;
            for (size_t i = 0; i < info[1]; ++i)
                if (info[i + 2] > 127)
                    return false;
        }
        return true;
    }
};
} // namespace hap
