#include "common/byte_partition.hpp"
#include "values/space.hpp"
#include <array>
#include <bit>

namespace hap::rt::transient {
namespace {
using Group = BytePartition;
// Keep masks in a fixed local block or at the uncommitted end of
// the result area. Each group can then append in order, without a
// separate pass to count the matches.
template <unsigned N> class Matches {
    static constexpr unsigned block = 1024;
    static constexpr unsigned width = Group::chunk;
    std::array<uint64_t, (block / width) * N> local;
    const uint8_t* levels;
    const Group::Scan scan;

    size_t read(std::string_view bytes, uint64_t* masks) {
        const auto size = bytes.size();
        if (!size)
            return 0;
        const auto first = reinterpret_cast<const uint8_t*>(bytes.data());
        if (size < width) {
            uint8_t pad[width]{};
            std::memcpy(pad, first, size);
            scan(pad, pad, masks, levels);
            for (unsigned k = 0; k < N; ++k)
                masks[k] &= (uint64_t{1} << size) - 1;
            return 1;
        }
        const auto vectors = (size + width - 1) / width;
        scan(first, first + size - width, masks, levels);
        // The last vector ends exactly at the input boundary. Drop
        // bytes already covered by its predecessor.
        const auto overlap = vectors * width - size;
        if (overlap)
            for (unsigned k = 0; k < N; ++k)
                masks[(vectors - 1) * N + k] >>= overlap;
        return vectors;
    }

    static uint32_t* append(uint32_t* out, uint32_t* end, const uint64_t* masks, size_t vectors,
                            uint32_t base = 0) {
        for (size_t i = 0; i < vectors; ++i, base += width) {
            auto bits = masks[i * N];
            if (!bits)
                continue;
            const auto room = end - out;
            if (room < width && std::popcount(bits) > room)
                return nullptr;
            if (bits == UINT64_MAX) {
                for (unsigned j = 0; j < width; ++j)
                    out[j] = base + j;
                out += width;
                continue;
            }
            do {
                *out++ = base + std::countr_zero(bits);
                bits &= bits - 1;
            } while (bits);
        }
        return out;
    }

    static void describe(Node& node, uint32_t* items, uint32_t* first, uint32_t* end, bool typed) {
        node = {typed ? Layout::indices : Layout::positions, static_cast<uint32_t>(end - first),
                first != end ? first : items};
    }

    // Exact-fit results are still possible when temporary masks would
    // displace the final offsets. Count in bounded blocks in this case.
    uint32_t* blocked(std::string_view bytes, unsigned typed, Node* nodes, uint32_t* items, size_t room) {
        std::array<uint32_t, N> counts{};
        for (size_t base = 0; base < bytes.size(); base += block) {
            const auto vectors = read(bytes.substr(base, block), local.data());
            for (size_t i = 0; i < vectors; ++i)
                for (unsigned j = 0; j < N; ++j)
                    counts[j] += std::popcount(local[i * N + j]);
        }
        std::array<uint32_t*, N> next;
        uint32_t* at = items;
        for (unsigned j = 0; j < N; ++j) {
            if (counts[j] > room)
                return nullptr;
            next[j] = at;
            describe(nodes[j], items, at, at + counts[j], (typed >> j) & 1);
            at += counts[j];
            room -= counts[j];
        }
        for (size_t base = 0; at != items && base < bytes.size(); base += block) {
            const auto vectors = read(bytes.substr(base, block), local.data());
            for (unsigned j = 0; j < N; ++j) {
                next[j] = append(next[j], at, local.data() + j, vectors, static_cast<uint32_t>(base));
                if (!next[j])
                    return nullptr;
            }
        }
        return at;
    }

    uint32_t* place(std::string_view bytes, unsigned typed, Node* nodes, uint32_t* items, size_t room,
                    uint64_t* masks) {
        const auto vectors = read(bytes, masks);
        auto at = items;
        for (unsigned j = 0; j < N; ++j) {
            auto first = at;
            at = append(first, items + room, masks + j, vectors);
            if (!at)
                return nullptr;
            describe(nodes[j], items, first, at, (typed >> j) & 1);
        }
        return at;
    }

  public:
    Matches(Group::Scan kernel, const uint8_t* descriptor)
        : levels(descriptor + Group::selectors), scan(kernel) {}

    Word build(std::string_view bytes, unsigned typed, Space& space) {
        const auto mark = space.cursor;
        if (Space::capacity - mark < sizeof(Node) * N + 8)
            return 0;
        auto nodes = space.take<Node>(N);
        const auto start = space.cursor;
        const auto room = (Space::capacity - start) / sizeof(uint32_t);
        const auto size = (bytes.size() + width - 1) / width * N;
        const auto need = size <= local.size() ? 0 : size;
        uint32_t* items = nullptr;
        uint32_t* at = nullptr;
        if (2 * need < room) {
            const auto limit = room - 2 * need;
            items = space.take<uint32_t>(limit);
            auto masks = need ? space.take<uint64_t>(need) : local.data();
            at = place(bytes, typed, nodes, items, limit, masks);
        }
        if (!at && need) {
            space.cursor = start;
            items = space.take<uint32_t>(room);
            at = blocked(bytes, typed, nodes, items, room);
        }
        if (!at) {
            space.cursor = mark;
            return 0;
        }
        space.cursor = start + Space::extent<uint32_t>(std::max<size_t>(1, at - items));
        return reinterpret_cast<Word>(nodes) | object_tag;
    }
};
} // namespace

HAP_ENTRY Word hp_local_partition(Word data, Group::Scan scan, const uint8_t* descriptor, Space* space) {
    std::string_view bytes;
    if (!descriptor || !scan || !byte_span(data, bytes) || bytes.size() > 65536)
        return 0;
    const auto typed = descriptor[Group::typed];
    switch (descriptor[Group::count]) {
    case 2:
        return Matches<2>(scan, descriptor).build(bytes, typed, *space);
    case 3:
        return Matches<3>(scan, descriptor).build(bytes, typed, *space);
    case 4:
        return Matches<4>(scan, descriptor).build(bytes, typed, *space);
    default:
        return 0;
    }
}
} // namespace hap::rt::transient
