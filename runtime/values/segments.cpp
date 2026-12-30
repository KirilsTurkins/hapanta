#include "values/spellings.hpp"
#include "common/byte_window.hpp"
#include "values/utf8.hpp"
#include "array/pattern.hpp"
#include "common/value_ordinal.hpp"
#include "common/byte_partition.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstring>

namespace hap::rt::transient {
namespace {
// A part and its enclosing box live in one fixed array. The original
// bytes remain borrowed, including overlapping or repeated ranges.
struct BytePart {
    Node bytes;
    Word item;
    Node box;

    Word assign(std::string_view view) {
        bytes = {Layout::bytes, static_cast<uint32_t>(view.size()), view.empty() ? "" : view.data()};
        item = reinterpret_cast<Word>(&bytes) | object_tag;
        box = {Layout::box, 1, &item};
        return reinterpret_cast<Word>(&box) | object_tag;
    }
};

struct Ranges {
    std::string_view bytes;
    const uint32_t* lo;
    const uint32_t* hi;
    uint32_t size;

    bool read(Word start, Word stop, Word data) {
        auto starts = object(start, Layout::indices);
        auto stops = object(stop, Layout::indices);
        if (!starts || !stops || !starts->size || starts->size != stops->size || !byte_span(data, bytes))
            return false;
        size = starts->size;
        lo = static_cast<const uint32_t*>(starts->data);
        hi = static_cast<const uint32_t*>(stops->data);
        return true;
    }
    template <bool Text, class Visit> bool each(int64_t left, int64_t right, Visit visit) const {
        for (size_t i = 0; i < size; ++i) {
            // Each displacement is the signed extension of a u32 magnitude.
            const int64_t first = lo[i] + left, last = hi[i] + right;
            if (first < 0 || last < first || last > UINT32_MAX || static_cast<uint64_t>(last) > bytes.size())
                return false;
            auto part = bytes.substr(static_cast<size_t>(first), static_cast<size_t>(last - first));
            if constexpr (Text) {
                if (invalid_utf8(part) != part.npos)
                    return false;
            }
            visit(i, part);
        }
        return true;
    }
};

template <bool Text> Word parts(Word start, Word stop, Word data, Space& space, int64_t left, int64_t right) {
    Ranges ranges;
    if (!ranges.read(start, stop, data))
        return 0;
    if constexpr (Text) {
        auto pieces = space.take<TextItem>(ranges.size);
        // Every slice length is already bounded by UINT32_MAX.
        if (!pieces ||
            !ranges.each<true>(left, right, [&](size_t i, std::string_view part) { pieces[i].assign(part); }))
            return 0;
        return space.put(Layout::strings, pieces, ranges.size);
    } else {
        auto items = space.take<BytePart>(ranges.size);
        auto boxes = space.take<Word>(ranges.size);
        if (!items || !boxes || !ranges.each<false>(left, right, [&](size_t i, std::string_view part) {
                boxes[i] = items[i].assign(part);
            }))
            return 0;
        return boxed(space, boxes, ranges.size, 0);
    }
}

template <bool Text> Word cut_ranges(Word ranges, Word data, Space& space) {
    const auto row = object(ranges, Layout::fields);
    if (!row || row->size != 2)
        return 0;
    return parts<Text>(field_value(ranges, "start"), field_value(ranges, "stop"), data, space, 0, 0);
}
} // namespace

HAP_ENTRY Word hp_local_cut(Word ranges, Word data, Word, Space* space) {
    return cut_ranges<false>(ranges, data, *space);
}
HAP_ENTRY Word hp_local_parts(Word start, Word stop, Word data, Space* space, int64_t left, int64_t right) {
    return parts<false>(start, stop, data, *space, left, right);
}
HAP_ENTRY Word hp_local_text_parts(Word start, Word stop, Word data, Space* space, int64_t left,
                                    int64_t right) {
    return parts<true>(start, stop, data, *space, left, right);
}
HAP_ENTRY Word hp_local_match_parts(Word start, Word stop, Word data, Space*, Word expected, uint64_t code) {
    Ranges ranges;
    Spellings names;
    if (!ranges.read(start, stop, data) || !names.read(expected))
        return 0;
    const auto plan = PartMatch::read(code);
    bool same = names.size == ranges.size;
    // A bad range or invalid UTF-8 later in the input must still fault
    // even after an unequal count or a mismatch at the first key.
    if (!ranges.each<true>(plan.left, plan.right, [&](size_t i, std::string_view part) {
            if (same)
                same = equal_bytes(part, names[i]);
        }))
        return 0;
    return truth_word(same != plan.different);
}
namespace {
// For a valid UTF-8 literal every match lies on scalar boundaries.
// A raw byte delimiter can cut through a scalar. Its resulting fields
// must instead be checked independently before being published.
struct Segments {
    std::string_view needle, data;

    bool read(Word delimiter, Word x, Utf8Prefix prefix) {
        return text_span(delimiter, needle) && text_span(x, data) && bounded() &&
               invalid_offset(needle, prefix) == needle.npos && invalid_offset(data, prefix) == data.npos;
    }
    bool bounded() const {
        return !needle.empty() && needle.size() <= Space::span_limit && data.size() <= 65536;
    }
    template <class Emit> void fields(Emit emit) const {
        size_t start = 0;
        patterns::byte_matches<false>(needle, data, false, [&](size_t pos) {
            emit(data.substr(start, pos - start));
            start = pos + needle.size();
        });
        emit(data.substr(start));
    }

    template <bool Text> Word materialize(Space& space) const {
        // Non-overlapping cuts bound the number of fields. Commit only
        // the descriptors actually written to the available suffix.
        return space.generate<TextItem>(
            Layout::strings, 1 + data.size() / needle.size(), [&](std::span<TextItem> out) {
                size_t used = 0;
                fields([&](std::string_view part) {
                    if (used >= out.size() || (!Text && invalid_utf8(part) != part.npos) ||
                        !out[used].assign(part))
                        used = data.npos;
                    else
                        ++used;
                });
                return used;
            });
    }

    size_t count() const {
        if (needle.size() == 1)
            return 1 + static_cast<size_t>(std::count(data.begin(), data.end(), needle.front()));
        size_t n = 1;
        patterns::byte_matches<false>(needle, data, false, [&](size_t) { ++n; });
        return n;
    }

    Word select(int64_t index, Space& space) const {
        // A one-byte delimiter cannot overlap itself. A right-to-left
        // search therefore sees exactly the same cuts. General strings
        // keep left-to-right cuts even for negative indices.
        if (index < 0 && needle.size() == 1) {
            auto rest = data;
            for (;;) {
                auto end = rest.rfind(needle.front());
                if (++index == 0)
                    return space.span(Layout::text, end == rest.npos ? rest : rest.substr(end + 1));
                if (end == rest.npos)
                    return 0;
                rest.remove_suffix(rest.size() - end);
            }
        }
        if (index < 0)
            index += static_cast<int64_t>(count());
        if (index < 0 || static_cast<size_t>(index) > data.size() / needle.size())
            return 0;
        // Bound per-candidate work on repeated prefixes. Long patterns
        // use the ordinary linear matcher, including its non-overlap rule.
        if (needle.size() <= 8) {
            auto rest = data;
            for (;;) {
                const auto end = rest.find(needle);
                if (index == 0)
                    return space.span(Layout::text, rest.substr(0, end));
                if (end == rest.npos)
                    return 0;
                --index;
                rest.remove_prefix(end + needle.size());
            }
        }
        Word result = 0;
        fields([&](std::string_view part) {
            if (index-- == 0)
                result = space.span(Layout::text, part);
        });
        return result;
    }

    Word replace(std::string_view glue, Space& space, BytePartition::Rewrite rewrite) const {
        if (needle.size() == 1 && glue.size() == 1) {
            if (data.size() > Space::span_limit)
                return 0;
            return space.generate<char>(Layout::text, data.size(), [&](std::span<char> buffer) {
                if (buffer.size() != data.size())
                    return data.npos;
                auto out = buffer.data();
                if (rewrite && data.size() >= BytePartition::chunk) {
                    const uint8_t pair[]{static_cast<uint8_t>(needle.front()),
                                         static_cast<uint8_t>(needle.front() ^ glue.front())};
                    rewrite(data.data(), data.data() + data.size() - BytePartition::chunk, out, pair);
                } else
                    std::replace_copy(data.begin(), data.end(), out, needle.front(), glue.front());
                return data.size();
            });
        }
        return space.generate<char>(Layout::text, Space::span_limit, [&](std::span<char> out) {
            size_t used = 0;
            bool first = true;
            auto append = [&](std::string_view value) {
                if (used > out.size() || value.size() > out.size() - used)
                    used = data.npos;
                else if (!value.empty()) {
                    std::memcpy(out.data() + used, value.data(), value.size());
                    used += value.size();
                }
            };
            fields([&](std::string_view part) {
                if (!first)
                    append(glue);
                first = false;
                append(part);
            });
            return used;
        });
    }
};
} // namespace

HAP_ENTRY Word hp_local_segment_text(Word delimiter, Word x, Word, Space* space) {
    if (object(delimiter, Layout::fields))
        return cut_ranges<true>(delimiter, x, *space);
    Segments parts;
    if (!byte_span(delimiter, parts.needle) || !byte_span(x, parts.data) || !parts.bounded())
        return 0;
    return parts.materialize<false>(*space);
}

HAP_ENTRY Word hp_local_split_text(Word delimiter, Word x, Utf8Prefix prefix, Space* space) {
    Segments parts;
    return parts.read(delimiter, x, prefix) ? parts.materialize<true>(*space) : 0;
}

// With an ASCII delimiter, every cut in valid UTF-8 is a scalar
// boundary. Accumulate high bits while finding the cuts and validate
// at most once, before committing any borrowed descriptors.
HAP_ENTRY Word hp_local_split_ascii(const BytePartition::Text* plan, Word x, Utf8Prefix prefix,
                                     Space* space) {
    std::string_view data;
    if (!text_span(x, data) || data.size() > 65536)
        return 0;
    const auto n = data.size();
    return space->generate<TextItem>(Layout::strings, n + 1, [&](std::span<TextItem> out) {
        size_t used = 0, start = 0, at = 0;
        auto put = [&](size_t end) {
            if (used >= out.size() || !out[used].assign(data.substr(start, end - start)))
                return false;
            ++used;
            start = end + 1;
            return true;
        };
        bool non_ascii = false;
        constexpr size_t chunk = BytePartition::chunk;
        static_assert(chunk == 64);
        std::array<uint64_t, 16> masks;
        while (n - at >= chunk) {
            const auto count = std::min(n - at, chunk * masks.size());
            const auto blocks = (count + chunk - 1) / chunk;
            const auto* first = reinterpret_cast<const uint8_t*>(data.data() + at);
            non_ascii |= plan->scan(first, first + count - chunk, masks.data(), &plan->delimiter) != 0;
            // A final unaligned vector ends exactly at the input bound.
            // Suppress its overlap and align its first new lane to zero.
            masks[blocks - 1] >>= blocks * chunk - count;
            for (size_t i = 0; i < blocks; ++i) {
                auto m = masks[i];
                while (m) {
                    if (!put(at + i * chunk + std::countr_zero(m)))
                        return data.npos;
                    m &= m - 1;
                }
            }
            at += count;
        }
        // Short inputs and tails. Each addition stays within its byte.
        // Only a zero XOR lane can leave its high bit clear.
        constexpr uint64_t low = 0x7f7f7f7f7f7f7f7full;
        const auto repeated = 0x0101010101010101ull * plan->delimiter;
        uint64_t high = 0;
        for (; n - at >= 8; at += 8) {
            uint64_t word;
            std::memcpy(&word, data.data() + at, 8);
            high |= word;
            const auto delta = word ^ repeated;
            auto m = ~(((delta & low) + low) | delta | low);
            while (m) {
                if (!put(at + std::countr_zero(m) / 8))
                    return data.npos;
                m &= m - 1;
            }
        }
        non_ascii |= (high & ~low) != 0;
        for (; at < n; ++at) {
            const auto c = static_cast<uint8_t>(data[at]);
            non_ascii |= c >= 128;
            if (c == plan->delimiter && !put(at))
                return data.npos;
        }
        if (non_ascii && invalid_offset(data, prefix) != data.npos)
            return data.npos;
        return put(n) ? used : data.npos;
    });
}

HAP_ENTRY Word hp_local_split_count(Word delimiter, Word x, Utf8Prefix prefix, Space*) {
    Segments parts;
    return parts.read(delimiter, x, prefix) ? number_word(static_cast<int64_t>(parts.count())) : 0;
}
HAP_ENTRY Word hp_local_split_empty(Word delimiter, Word x, Word negate, Space*, Utf8Prefix prefix) {
    Segments parts;
    // Even the empty string yields one field for a nonempty delimiter.
    return parts.read(delimiter, x, prefix) ? truth_word(negate != 0) : 0;
}
HAP_ENTRY Word hp_local_split_item(Word delimiter, Word x, Word key, Space* space, Utf8Prefix prefix) {
    Segments parts;
    int64_t index;
    if (!bracket_ordinal(scalar(key), index) || !parts.read(delimiter, x, prefix))
        return 0;
    return parts.select(index, *space);
}
HAP_ENTRY Word hp_local_replace_text(Word delimiter, Word x, Word separator, Space* space, Utf8Prefix prefix,
                                      BytePartition::Rewrite rewrite) {
    Segments parts;
    std::string_view glue;
    if (!parts.read(delimiter, x, prefix) || !text_span(separator, glue))
        return 0;
    return glue == parts.needle ? x : parts.replace(glue, *space, rewrite);
}
} // namespace hap::rt::transient
