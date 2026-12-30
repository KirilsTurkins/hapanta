#pragma once
#include "common/loop.hpp"
#include <array>
#include <string>

namespace hap::ir {
// Byte addresses are always ports, never integer values. A source
// interval is half open and a write returns the next free position.
struct ByteSpan {
    enum class Kind { find, literal, decimal, copy, expand, fill, compare, encode_runs, decode_runs };
    Kind kind;
    unsigned src = loop::port_limit, dst = loop::port_limit;
    std::string text;
    // Each entry contains up to two output bytes and a length in
    // bits 16..17, indexed by the original unsigned byte.
    std::array<uint32_t, 256> entries{};
    uint8_t delimiter = 0;
    unsigned width = 0, limit = 0;
    bool run_codec() const {
        return kind == Kind::encode_runs || kind == Kind::decode_runs;
    }
    bool packed_runs() const {
        return kind == Kind::encode_runs && width >= 64 && !(width % 32);
    }
    unsigned arguments() const {
        switch (kind) {
        case Kind::find:
        case Kind::literal:
            return 1;
        case Kind::encode_runs:
        case Kind::decode_runs:
        case Kind::decimal:
            return 2;
        default:
            return 3;
        }
    }
    bool reads() const {
        return run_codec() || kind == Kind::find || kind == Kind::copy || kind == Kind::expand ||
               kind == Kind::compare;
    }
    bool writes() const {
        return kind != Kind::find && kind != Kind::compare;
    }
    bool valid() const {
        if (run_codec())
            return src != dst && width >= 1 && width <= 255 && limit > 0 && limit <= width / 2 + 1;
        if (kind > Kind::decode_runs || text.size() > 4096)
            return false;
        if (kind == Kind::expand) {
            if (src == dst)
                return false;
            for (auto x : entries)
                if ((x >> 16) < 1 || (x >> 16) > 2)
                    return false;
        }
        return true;
    }
};
} // namespace hap::ir
