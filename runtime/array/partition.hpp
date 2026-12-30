#pragma once

#include "array/pattern.hpp"
#include "array/ranges.hpp"

#include <optional>

#include <algorithm>

namespace hap::rt::patterns {
// A cut position consumes the delimiter itself. All other positions
// are retained unless a second, independent flag vector filters them.
// A scalar record is unambiguous: a literal delimiter is always a vector.
class Partition {
    P cuts = nullptr;
    P keep = nullptr;
    std::optional<Ranges> ranges;
    bool abstract = false;

    void check(const V& flags, const V& data) {
        if (flags.kind != Kind::flag || flags.shape.size() != 1)
            throw std::invalid_argument("cut and keep must be flag vectors");
        auto& mask = flags.shape.front();
        auto& axis = data.shape.front();
        if (mask.name != axis.name ||
            (mask.length != unknown && axis.length != unknown && mask.length != axis.length))
            throw std::invalid_argument("partition mask must match the data axis");
        abstract |= flags.form;
    }

  public:
    Partition(const V& spec, const V& data) : abstract(spec.form || data.form) {
        if (spec.kind != Kind::record || !spec.scalar()) {
            validate(spec, data, true);
            return;
        }
        vector_keys(data);
        const auto& fields = spec.get<Fields>();
        if (fields.contains("start") || fields.contains("stop")) {
            if (fields.size() != 2 || !fields.contains("start") || !fields.contains("stop"))
                throw std::invalid_argument("expected both start and stop vectors");
            ranges.emplace(fields.at("start"), fields.at("stop"), data);
            abstract |= ranges->form();
            return;
        }
        if (!fields.contains("cut") || fields.size() != (fields.contains("keep") ? 2u : 1u))
            throw std::invalid_argument("expected cut and optional keep masks");
        cuts = &fields.at("cut");
        check(*cuts, data);
        if (fields.contains("keep")) {
            keep = &fields.at("keep");
            check(*keep, data);
            auto m = cuts->shape.front().length, n = keep->shape.front().length;
            if (m != unknown && n != unknown && m != n)
                throw std::invalid_argument("partition masks must have equal lengths");
        }
    }

    bool form() const {
        return abstract;
    }
    bool masked() const {
        return cuts != nullptr;
    }
    bool filtered() const {
        return keep != nullptr;
    }
    bool indexed() const {
        return ranges.has_value();
    }
    size_t extent() const {
        return ranges ? ranges->count() : unknown;
    }
    bool empty() const {
        return indexed() && !extent();
    }
    // Flag buffers contain canonical bytes. The high byte of this
    // product sums eight lanes with no carry from a neighbouring byte.
    static size_t population(std::span<const uint8_t> bits) {
        size_t result = 0, i = 0;
        for (; bits.size() - i >= 8; i += 8) {
            uint64_t word;
            std::memcpy(&word, bits.data() + i, 8);
            result += (word * UINT64_C(0x0101010101010101)) >> 56;
        }
        for (; i < bits.size(); ++i)
            result += bits[i];
        return result;
    }
    size_t length(size_t lo, size_t hi) const {
        return keep ? population(elements<uint8_t>(*keep).subspan(lo, hi - lo)) : hi - lo;
    }
    size_t count() const {
        if (ranges)
            return ranges->count();
        return cuts ? 1 + population(elements<uint8_t>(*cuts)) : 0;
    }

    template <class Emit> void parts(const V& spec, const V& data, Emit emit) const {
        if (ranges)
            return ranges->parts(emit);
        if (!cuts)
            return segments(spec, data, emit);
        auto bits = elements<uint8_t>(*cuts);
        size_t start = 0;
        while (start < bits.size()) {
            auto mark = std::memchr(bits.data() + start, 1, bits.size() - start);
            if (!mark)
                break;
            auto at = static_cast<size_t>(static_cast<const uint8_t*>(mark) - bits.data());
            emit(start, at);
            start = at + 1;
        }
        emit(start, bits.size());
    }

    // Work in contiguous runs, including when a very long quoted value
    // has just one escaped character in the middle.
    template <class Emit> void runs(size_t lo, size_t hi, Emit emit) const {
        if (!keep) {
            emit(lo, hi);
            return;
        }
        auto bits = elements<uint8_t>(*keep);
        while (lo < hi) {
            if (!bits[lo]) {
                auto p = std::memchr(bits.data() + lo, 1, hi - lo);
                if (!p)
                    return;
                lo = static_cast<size_t>(static_cast<const uint8_t*>(p) - bits.data());
            }
            auto q = std::memchr(bits.data() + lo, 0, hi - lo);
            if (!q) {
                emit(lo, hi);
                return;
            }
            auto next = static_cast<size_t>(static_cast<const uint8_t*>(q) - bits.data());
            emit(lo, next);
            lo = next + 1;
        }
    }

    V piece(const V& data, size_t lo, size_t hi) const {
        if (!keep)
            return slice(data, 0, lo, hi);
        auto bits = elements<uint8_t>(*keep);
        while (lo < hi && !bits[lo])
            ++lo;
        while (lo < hi && !bits[hi - 1])
            --hi;
        if (lo == hi || !std::memchr(bits.data() + lo, 0, hi - lo))
            return slice(data, 0, lo, hi);
        std::vector<size_t> positions;
        runs(lo, hi, [&](size_t a, size_t b) {
            for (auto i = a; i < b; ++i)
                positions.push_back(i);
        });
        auto shape = data.shape;
        shape[0].length = positions.size();
        return gather_axis(data, std::move(shape), 0, positions);
    }
};
} // namespace hap::rt::patterns
