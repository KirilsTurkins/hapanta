#pragma once
#include "common/row_output.hpp"
#include "common/text_map.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace hap::ir {
struct RowGuard {
    enum class Kind { require, length, member };
    Kind kind;
    unsigned offset;
    bool invert = false;
    std::string set, result;
};
struct RowPiece {
    enum class Kind { literal, slice, map };
    Kind kind;
    unsigned offset, size;
    std::string data;
};
struct RowTransform {
    static constexpr auto entry = "hp_try_rows";
    bool dyad() const {
        return false;
    }
    std::string metadata() const {
        return {};
    }
    RowOutput output;
    std::vector<RowGuard> guards;
    std::vector<RowPiece> pieces;
    // Calculate storage independently of input data. The row kernel
    // writes at most bias + scale * input bytes, plus one padded word.
    RowOutput bounds() const {
        auto layout = output;
        layout.bias = layout.scale = 0;
        for (const auto& p : pieces) {
            if (p.kind == RowPiece::Kind::literal)
                layout.bias += unsigned(p.data.size());
            else if (p.kind == RowPiece::Kind::slice)
                layout.bias += p.size;
            else if (TextMap::valid(p.data)) {
                TextMap map{p.data.data()};
                unsigned largest = 0;
                for (unsigned i = 0; i < 128; ++i)
                    largest = std::max(largest, unsigned(map.size(uint8_t(i))));
                layout.scale += largest;
            }
        }
        for (const auto& g : guards)
            layout.bias = std::max(layout.bias, unsigned(g.result.size()));
        return layout;
    }
    bool valid() const {
        if (guards.size() > 64 || pieces.size() > 64 || output.split >= 128 || output.separator > 128 ||
            output.input > RowOutput::Input::bytes)
            return false;
        unsigned proved = 0;
        for (const auto& g : guards) {
            if (g.offset > 65536 || g.result.size() > 4096 || g.set.size() > 256)
                return false;
            if (g.kind == RowGuard::Kind::require)
                proved = std::max(proved, g.offset);
            else if (g.kind == RowGuard::Kind::member && g.offset >= proved)
                return false;
            else if (g.kind != RowGuard::Kind::length && g.kind != RowGuard::Kind::member)
                return false;
        }
        for (const auto& p : pieces) {
            if (p.kind == RowPiece::Kind::literal) {
                if (p.data.size() > 4096)
                    return false;
            } else if (p.kind == RowPiece::Kind::slice) {
                if (p.size > 256 || p.offset > proved || p.size > proved - p.offset)
                    return false;
            } else if (p.kind == RowPiece::Kind::map) {
                if (p.offset >= proved || !TextMap::valid(p.data))
                    return false;
                for (unsigned i = 0; i < 128; ++i)
                    if (TextMap{p.data.data()}.size(uint8_t(i)) > TextMap::width)
                        return false;
            } else
                return false;
        }
        return output.bias <= 65535 && output.scale <= 255 && bounds().encode() == output.encode();
    }
    uint64_t layout() const {
        return output.encode();
    }
};
} // namespace hap::ir
