#include "values/space.hpp"
#include "common/byte_shape.hpp"
#include "core/algorithm.hpp"

namespace hap::rt::transient {
namespace {
Word matrix(Space& space, std::string_view bytes, unsigned width) {
    auto cell = space.take<ByteMatrix>();
    if (!cell)
        return 0;
    *cell = {bytes, width};
    return space.put(Layout::byte_matrix, cell, bytes.size() / width);
}
} // namespace

HAP_ENTRY Word hp_local_fold_max(Word seed, Word data, const char* axis, Space*) {
    std::string_view bytes;
    if (seed || (axis && *axis) || !byte_span(data, bytes) || bytes.empty() || bytes.size() > 65536)
        return 0;
    const auto first = reinterpret_cast<const uint8_t*>(bytes.data());
    return byte_word(*std::max_element(first, first + bytes.size()));
}
HAP_ENTRY Word hp_local_fold_mul(Word seed, Word data, const char* axis, Space*) {
    auto dims = object(data, Layout::integers);
    if (!dims || seed || (axis && *axis) || !dims->size)
        return 0;
    auto values = static_cast<const Word*>(dims->data);
    int64_t product = 1;
    for (size_t i = 0; i < dims->size; ++i) {
        auto n = number_value(values[i]);
        if (n < 0 || n > 16384 || (product *= n) > 16384)
            return 0;
    }
    return number_word(product);
}
HAP_ENTRY Word hp_local_virtual_extent(Word, Word size, Word, Space*) {
    int64_t n;
    return number(size, n) && n >= 0 && n <= 16384 ? size : 0;
}
HAP_ENTRY Word hp_local_virtual_fill(Word value, Word size, Word, Space* space) {
    int64_t n;
    auto byte = scalar(value);
    if ((byte & mask) != byte_tag || !number(size, n) || n < 0 || n > 16384)
        return 0;
    auto out = space->take<uint8_t>(std::max<int64_t>(1, n));
    if (!out)
        return 0;
    std::fill_n(out, n, static_cast<uint8_t>(byte >> 3));
    return space->put(Layout::bytes, out, n);
}

// A reshape with an exact number of cells only changes the view.
// The byte kernel still requires a proof of the complete row pattern.
HAP_ENTRY Word hp_local_reshape(Word shape, Word data, Word, Space* space) {
    std::string_view bytes;
    auto dims = object(shape, Layout::integers);
    if (!dims || !byte_span(data, bytes) || bytes.size() > 16384 || (dims->size != 1 && dims->size != 2))
        return 0;
    auto values = static_cast<const Word*>(dims->data);
    const auto n = number_value(values[0]);
    if (dims->size == 1)
        return n == static_cast<int64_t>(bytes.size()) ? data : 0;
    const auto width = number_value(values[1]);
    if (n <= 0 || n > 16384 || width <= 0 || width > 16384 || n * width != static_cast<int64_t>(bytes.size()))
        return 0;
    return matrix(*space, bytes, static_cast<unsigned>(width));
}
Word mapped_rows(Word verb, const Node& data, Space& space) {
    const auto& fn = *handle(verb)->get<Closure>();
    if (fn.rules.size() != 1)
        return 0;
    const auto& r = fn.rules.front();
    auto& rows = *static_cast<const ByteMatrix*>(data.data);
    if (r.dyad || !r.rcell || r.rform || r.residual || r.literal || r.effect || r.returns.form || r.index ||
        r.counter || r.kernel || r.column_kernel || r.words || !r.bytes.kernel || !r.right.form ||
        r.right.kind != Kind::u8 || r.right.shape.size() != 1 || named(r.right.shape) ||
        !r.right.shape[0].variable.empty() || r.right.shape[0].length != rows.width)
        return 0;
    auto shape = ByteShape::read(r.bytes.dimensions);
    if ((shape.mode != ByteMode::digits && shape.mode != ByteMode::fields) || shape.input != rows.width ||
        !shape.output)
        return 0;
    auto size = size_t(data.size) * shape.output;
    auto out = space.take<uint8_t>(size);
    if (!out || r.bytes.kernel(reinterpret_cast<const uint8_t*>(rows.bytes.data()), out, data.size))
        return 0;
    return matrix(space, {reinterpret_cast<const char*>(out), size}, shape.output);
}
} // namespace hap::rt::transient
