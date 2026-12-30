#include "array/partition.hpp"
#include "array/filtered.hpp"
#include "core/cells.hpp"
#include "text/utf8.hpp"
#include "core/algorithm.hpp"
#include "core/word_output.hpp"
#include "core/columns.hpp"
#include <array>
#include "common/recurrence.hpp"

namespace hap::rt {
namespace {
V cut(const V& needle, const V& data) {
    patterns::Partition partition(needle, data);
    auto inner = describe_value(data);
    inner.shape[0] = {data.shape[0].name, unknown, {}};
    auto proto = box(std::move(inner));
    if (partition.form()) {
        proto.shape = vector_shape(partition.extent());
        return proto;
    }
    V dense;
    P source = &data;
    if (borrowed(data)) {
        dense = materialize(data);
        source = &dense;
    }
    Cells parts;
    parts.reserve(partition.count());
    partition.parts(needle, *source,
                    [&](size_t lo, size_t hi) { parts.push_back(box(partition.piece(*source, lo, hi))); });
    auto size = parts.size();
    return stored(Kind::box, std::move(parts), vector_shape(size), std::move(proto));
}

V lengths(const patterns::Partition& partition, const V& needle, const V& data, bool measure) {
    Numbers out;
    out.reserve(measure ? 2 : partition.count());
    size_t first = 0;
    partition.parts(needle, data, [&](size_t lo, size_t hi) {
        if (measure && out.size() > 1)
            return;
        auto n = partition.length(lo, hi);
        if (measure && !out.empty() && first == n)
            return;
        first = n;
        out.emplace_back(Integer::natural(n));
    });
    const auto n = out.size();
    return stored(Kind::integer, std::move(out), vector_shape(n));
}
V words(const patterns::Partition& partition, const V& needle, const V& data) {
    auto bytes = byte_view(data);
    // Two complete UTF-8 strings cannot match inside a scalar. Arbitrary
    // byte patterns can, so those pieces need their own validation.
    const bool known = !partition.masked() && !partition.indexed() && whole_text(data) && whole_text(needle);
    Strings out;
    out.reserve(partition.count());
    bool valid = true;
    partition.parts(needle, data, [&](size_t lo, size_t hi) {
        if (!valid)
            return;
        auto& piece = out.emplace_back();
        partition.runs(lo, hi,
                       [&](size_t start, size_t end) { piece.append(bytes.substr(start, end - start)); });
        if (!known && invalid_utf8(piece) != piece.npos)
            valid = false;
    });
    if (!valid)
        return {};
    const auto n = out.size();
    return stored(Kind::text, std::move(out), vector_shape(n));
}

// A verified one-use consumer opens its box and immediately reduces the
// slice. Keep the usual scalar invocation, index and assembly semantics
// while replacing all segment copies by views of the original storage.
V read_cells(const patterns::Partition& partition, const V& needle, const V& data, const V& fn, Site site) {
    std::vector<size_t> ends;
    auto count = partition.count();
    if (!partition.indexed() && !partition.masked()) {
        partition.parts(needle, data, [&](size_t, size_t hi) { ends.push_back(hi); });
        count = ends.size();
    }
    const auto frame = vector_shape(count);
    CellResults results;
    size_t i = 0;
    auto visit = [&](size_t start, size_t end) {
        Scope scratch;
        if (arena.current_index == unknown)
            arena.current_index = i;
        auto item = box(borrow_slice(data, start, end));
        auto value = invoke(fn, nullptr, &item, site);
        results.append_cell(i++, frame, value);
    };
    if (ends.empty())
        partition.parts(needle, data, visit);
    else {
        size_t start = 0;
        for (auto end : ends) {
            visit(start, end);
            start = end + needle.size();
        }
    }
    return std::move(results.out);
}

// A strict text decode of each opened piece accepts packed scalar
// words as well as bytes. Replay invalid pieces through the ordinary
// mapper to report the original error within the correct range.
V scalar_words(const patterns::Partition& partition, const V& needle, const V& data) {
    auto codes = elements<uint32_t>(data);
    Strings out;
    out.reserve(partition.count());
    bool valid = true;
    partition.parts(needle, data, [&](size_t lo, size_t hi) {
        if (!valid)
            return;
        auto& piece = out.emplace_back();
        piece.reserve(hi - lo);
        partition.runs(lo, hi, [&](size_t start, size_t end) {
            for (auto i = start; i < end; ++i) {
                if (!valid_scalar(codes[i])) {
                    valid = false;
                    return;
                }
                uint8_t bytes[4];
                auto used = write_scalar(codes[i], bytes);
                piece.append(reinterpret_cast<const char*>(bytes), used);
            }
        });
    });
    if (!valid)
        return {};
    const auto n = out.size();
    return stored(Kind::text, std::move(out), vector_shape(n));
}

enum class Use { length, widths, text, scalars, read };
template <Use use> P mapped(P needle, P data, P fn, Site cut_site, Site map_site) {
    return result(map_site, [&] {
        auto partition = at(cut_site, [&] { return patterns::Partition(*needle, *data); });
        if (!partition.form() && !partition.empty()) {
            if constexpr (use == Use::length || use == Use::widths)
                return lengths(partition, *needle, *data, use == Use::widths);
            if constexpr (use == Use::text || use == Use::scalars) {
                if (data->kind == Kind::u8 && !named(data->shape)) {
                    auto result = words(partition, *needle, *data);
                    if (result.payload)
                        return result;
                }
            }
            if constexpr (use == Use::scalars) {
                if ((data->kind == Kind::character || data->kind == Kind::u32) && !named(data->shape)) {
                    auto result = scalar_words(partition, *needle, *data);
                    if (result.payload)
                        return result;
                }
            }
            if constexpr (use == Use::read)
                if (!partition.filtered() && slice_type(data->kind))
                    return read_cells(partition, *needle, *data, *fn, map_site);
        }
        auto parts = at(cut_site, [&] { return cut(*needle, *data); });
        return each(*fn, nullptr, &parts, map_site);
    });
}

// The descriptor contains two (level, mode) pairs followed by the
// comparison, comparison, cut and map sites, in source execution order.
template <Use use> P filtered(P markers, P data, P fn, Site plan, CompareBytes cuts, CompareBytes retain) {
    const auto first = ByteThreshold::read(plan);
    const auto second = ByteThreshold::read(plan + 2);
    if (!markers->form && !data->form && markers->kind == Kind::u8 && markers->shape.size() == 1 &&
        data->shape == markers->shape && data->kind == Kind::u8 &&
        (use != Use::text || !named(data->shape))) {
        patterns::Filter filter{elements<uint8_t>(*markers), first, second, cuts, retain};
        if constexpr (use == Use::text) {
            auto out = filter.words(*data);
            if (out.payload)
                return keep(std::move(out));
        } else
            return keep(filter.lengths(use == Use::widths));
    }
    // A domain fault or an invalid UTF-8 fragment must still identify
    // the same operation and piece as the ordinary map.
    auto location = plan + 4;
    auto compare = [&](ByteThreshold level) {
        auto threshold = stored(Kind::u8, Bytes{level.level});
        auto flags = compare_bytes(level.test, level.left, &threshold, markers, location);
        location += std::strlen(location) + 1;
        return flags;
    };
    Fields fields;
    fields.emplace("cut", compare(first));
    fields.emplace("keep", compare(second));
    auto spec = complete_record(record(std::move(fields)));
    return mapped<use>(&spec, data, fn, location, location + std::strlen(location) + 1);
}
} // namespace

// A seed contains one little-endian word per state field, followed
// by the two source locations. Carry the state across retained runs of
// the same piece, including the case where every item is filtered out.
namespace {
using RecordStep = uint64_t (HAPANTA_CALL *)(uint64_t*, const void*, void* const*, size_t);
template <class Step>
P segment_fold(P needle, P data, P fn, Site plan, Step step, RecurrenceShape shape, Site layout) {
    constexpr bool fields = std::is_same_v<Step, RecordStep>;
    const auto slots = fields ? static_cast<unsigned char>(layout[4]) : 1u;
    const auto cut_site = plan + slots * 8;
    const auto map_site = cut_site + std::strlen(cut_site) + 1;
    return result(map_site, [&] {
        auto partitions = at(cut_site, [&] { return patterns::Partition(*needle, *data); });
        if (!partitions.form() && !partitions.empty() && spelling(data->kind) == scalar_name(shape.input) &&
            data->size() < (uint64_t{1} << 48) && arena.depth + 1 < call_depth_limit) {
            size_t count = partitions.count();
            if (!partitions.masked() && !partitions.indexed())
                partitions.parts(*needle, *data, [&](size_t, size_t) { ++count; });
            std::array<unsigned, max_state_fields> width{};
            std::array<uint8_t*, max_state_fields> dst{};
            auto output = [&](Scalar type, unsigned i) {
                auto column = word_output(kind_of(scalar_name(type)), vector_shape(count));
                width[i] = scalar_width(type);
                dst[i] = static_cast<uint8_t*>(writable_words(column));
                return column;
            };
            V out;
            if constexpr (fields) {
                auto p = layout + 5;
                Fields columns;
                for (unsigned i = 0; i < slots; ++i) {
                    auto type = Scalar(static_cast<unsigned char>(*p++));
                    auto size = static_cast<unsigned char>(*p++);
                    columns.emplace_hint(columns.end(), std::string(p, size), output(type, i));
                    p += size;
                }
                out = column_records(std::move(columns));
            } else
                out = output(shape.state, 0);
            const auto input = static_cast<const uint8_t*>(input_data(*data));
            const auto stride = scalar_width(shape.input);
            bool ok = true;
            partitions.parts(*needle, *data, [&](size_t lo, size_t hi) {
                if (!ok)
                    return;
                // The record step stages simultaneous updates after the
                // live fields. Only the live prefix needs initializing.
                uint64_t state[fields ? 2 * max_state_fields : 1];
                std::memcpy(state, plan, slots * 8);
                partitions.runs(lo, hi, [&](size_t start, size_t end) {
                    if (!ok || start == end)
                        return;
                    if constexpr (fields) {
                        ok = !step(state, input + start * stride, nullptr, end - start);
                    } else {
                        uint64_t next = 0;
                        ok = !step(state, input + start * stride, &next, end - start);
                        state[0] = next;
                    }
                });
                for (unsigned i = 0; i < slots; ++i) {
                    std::memcpy(dst[i], state + i, width[i]);
                    dst[i] += width[i];
                }
            });
            if (ok)
                return out;
        }
        // Recreate the first failing piece and the exact callback site.
        auto parts = at(cut_site, [&] { return cut(*needle, *data); });
        return each(*fn, nullptr, &parts, map_site);
    });
}
} // namespace
HAP_ENTRY P hp_segment_fold(P needle, P data, P fn, Site plan, Checked step, unsigned layout) {
    return segment_fold(needle, data, fn, plan, step, RecurrenceShape::read(layout), nullptr);
}
HAP_ENTRY P hp_segment_record(P needle, P data, P fn, Site plan, RecordStep step, Site layout) {
    unsigned bits;
    std::memcpy(&bits, layout, sizeof(bits));
    return segment_fold(needle, data, fn, plan, step, RecurrenceShape::read(bits), layout);
}

HAP_ENTRY P hp_cut(P a, P b, P, Site site) {
    return result(site, [&] { return cut(*a, *b); });
}
#define SEGMENT_MAP(mode)                                                                                    \
    HAP_ENTRY P hp_segment_##mode(P a, P b, P fn, Site cut_site, Site map_site) {                           \
        return mapped<Use::mode>(a, b, fn, cut_site, map_site);                                              \
    }
SEGMENT_MAP(length)
SEGMENT_MAP(widths)
SEGMENT_MAP(text)
SEGMENT_MAP(scalars)
SEGMENT_MAP(read)
#undef SEGMENT_MAP

#define FILTERED_MAP(mode)                                                                                   \
    HAP_ENTRY P hp_filtered_##mode(P marks, P data, P fn, Site spec, CompareBytes cut,                      \
                                    CompareBytes retain) {                                                   \
        return filtered<Use::mode>(marks, data, fn, spec, cut, retain);                                      \
    }
FILTERED_MAP(length)
FILTERED_MAP(widths)
FILTERED_MAP(text)
#undef FILTERED_MAP
} // namespace hap::rt
