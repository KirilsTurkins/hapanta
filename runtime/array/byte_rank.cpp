#include "core/algorithm.hpp"
#include "core/byte_output.hpp"
#include "common/byte_shape.hpp"
#include "core/slice.hpp"

namespace hap::rt {
bool ByteCells::accepts(const V& b) const {
    if (b.kind != Kind::u8 || b.form || !b.size())
        return false;
    const auto spec = ByteShape::read(dimensions);
    if (spec.elementwise())
        return true;
    return !b.scalar() && !named(b.shape) && b.shape.back().length == spec.input;
}
V ByteCells::run(const V& b) const {
    const auto spec = ByteShape::read(dimensions);
    auto shape = b.shape;
    if (!spec.elementwise())
        shape.back().length = spec.output;
    auto out = byte_output(spec.mode == ByteMode::predicate ? Kind::flag : Kind::u8, std::move(shape));
    if (kernel(elements<uint8_t>(b).data(), out.write<Bytes>().data(), b.size() / spec.input))
        return {};
    return out;
}

// The verifier checks the dimensions against the generated function.
// Keep the original operation for other widths, types and empty frames.
HAP_ENTRY P hp_byte_rank(P fn, P b, ByteKernel kernel, Site site, uint64_t dimensions) {
    return result(site, [&] {
        ByteCells map{kernel, dimensions};
        if (map.accepts(*b)) {
            auto out = map.run(*b);
            if (out.payload)
                return out;
        }
        auto data = materialize(*b);
        return map_rank(*fn, nullptr, &data, 1, 1, site);
    });
}
} // namespace hap::rt
