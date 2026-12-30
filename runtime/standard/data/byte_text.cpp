#include "common/byte_shape.hpp"
#include "array/block_text.hpp"
#include "core/algorithm.hpp"
#include "core/slice.hpp"
#include "core/text_output.hpp"
#include "core/packing.hpp"
#include "text/utf8.hpp"

namespace hap::rt {
HAP_ENTRY P hp_byte_rank(P, P, ByteKernel, Site, uint64_t);
HAP_ENTRY P hp_ravel(P, P, P, Site);
HAP_ENTRY P hp_join(P, P, P, Site);

namespace {
// The verifier checks the number and order of sites when combining
// instructions. Keep each site for fallback even in release builds.
Site next_site(Site s) {
    return s + std::strlen(s) + 1;
}
V replay(P fn, P input, ByteKernel kernel, Site tags, Site sites, uint64_t dimensions, P suffix) {
    Scope scope;
    auto rows = hp_byte_rank(fn, input, kernel, sites, dimensions);
    sites = next_site(sites);
    auto flat = hp_ravel(nullptr, rows, nullptr, sites);
    if (suffix) {
        sites = next_site(sites);
        flat = hp_join(flat, suffix, nullptr, sites);
    }
    return *hp_utf8(nullptr, flat, tags, next_site(sites));
}
} // namespace

HAP_ENTRY P hp_ascii_rank(P fn, P input, ByteKernel kernel, Site tags, uint64_t dimensions, P suffix) {
    const auto failure = next_site(tags);
    const auto sites = next_site(failure);
    return result(sites, [&] {
        ByteCells map{kernel, dimensions};
        if (!map.accepts(*input) || (suffix && (suffix->kind != Kind::u8 || suffix->form ||
                                                suffix->shape.size() != 1 || named(suffix->shape))))
            return replay(fn, input, kernel, tags, sites, dimensions, suffix);
        const auto shape = ByteShape::read(dimensions);
        const auto count = input->size() / shape.input;
        const auto tail = suffix ? byte_view(*suffix) : std::string_view{};
        std::string out;
        if (tail.size() > out.max_size() || count > (out.max_size() - tail.size()) / shape.output)
            return replay(fn, input, kernel, tags, sites, dimensions, suffix);
        const auto prefix = count * shape.output;
        // Every table entry is a complete ASCII character. A malformed
        // suffix reports a byte offset in the whole flattened vector.
        if (!tail.empty()) {
            const auto bad = invalid_utf8(tail);
            if (bad != tail.npos)
                return tag(failure, natural(prefix + bad));
        }
        auto word = generate_text(prefix + tail.size(), [&](uint8_t* dst) {
            if (kernel(elements<uint8_t>(*input).data(), dst, count))
                return std::string::npos;
            if (!tail.empty())
                std::memcpy(dst + prefix, tail.data(), tail.size());
            return prefix + tail.size();
        });
        if (!word.payload)
            return replay(fn, input, kernel, tags, sites, dimensions, suffix);
        return tag(tags, std::move(word));
    });
}
// Called only for a block layout proved for every remainder. The original
// body remains in the object for empty arrays, forms and other layouts.
HAP_ENTRY P hp_block_text(P source, ByteKernel kernel, const char* table, Site site, uint64_t dimensions) {
    if (!source || source->form || source->kind != Kind::u8 || source->shape.size() != 1 ||
        named(source->shape) || !source->size())
        return nullptr;
    EncodedBlocks blocks(source->size(), ByteShape::read(dimensions), table);
    const auto n = blocks.size(std::string{}.max_size());
    if (n == std::string::npos)
        return nullptr;
    auto word = at(site, [&] {
        auto src = elements<uint8_t>(*source).data();
        return generate_text(
            n, [&](uint8_t* dst) { return blocks.write(src, dst, kernel) ? n : std::string::npos; });
    });
    return word.payload ? keep(std::move(word)) : nullptr;
}

} // namespace hap::rt
