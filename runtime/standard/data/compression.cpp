#include "compression/stream.hpp"
#include "standard/data/providers.hpp"

namespace hap::rt::lib {
namespace {
template <class Decode> V decoded(Decode decode) {
    try {
        return decode();
    } catch (compression::Invalid&) {
        return invalid();
    } catch (compression::Limit&) {
        return outcome("limit");
    }
}
using Expand = compression::Part (*)(compression::View, compression::View, size_t, size_t);
V blocks(Expand expand, const V& options, const V& data) {
    auto dictionary = field(options, "dictionary");
    return decoded([&] {
        auto part = expand(octet_view(data), octet_view(dictionary), count(field(options, "window")),
                           count(field(options, "limit")));
        return tag("part", record({{"bytes", bytes(part.data)}, {"used", integer(int64_t(part.used))}}));
    });
}
} // namespace
HAP_STD(deflate,Sync) {
    return bytes(compression::deflate(octet_view(b), {}, true));
}
HAP_STD(deflate,Pack){
    return bytes(compression::deflate(octet_view(b), octet_view(a)));
}
HAP_STD(deflate,Unpack){
    return blocks(compression::inflate, a, b);
}
HAP_STD(gzip,Crc){
    return integer(compression::crc32(octet_view(b)));
}
HAP_STD(zstd,Sum){
    return integer(compression::xxh(octet_view(b)));
}
HAP_STD(zstd,Pack){
    try {
        return bytes(compression::zstandard(octet_view(b), octet_view(a)));
    } catch (compression::Invalid&) {
        throw std::invalid_argument("invalid Zstandard dictionary");
    }
}
HAP_STD(zstd,Unpack){
    return blocks(compression::unzstd, a, b);
}
HAP_STD(brotli,Pack){
    return bytes(compression::brotli(octet_view(b), octet_view(a)));
}
HAP_STD(brotli,Unpack){
    auto dictionary = field(a, "dictionary");
    return decoded([&] {
        return tag("bytes",
                   bytes(compression::unbrotli(octet_view(b), octet_view(dictionary),
                                               count(field(a, "limit")), truth(field(a, "shared")))));
    });
}
} // namespace hap::rt::lib
