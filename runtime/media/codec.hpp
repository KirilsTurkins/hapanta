#pragma once
#include "compression/stream.hpp"

namespace hap::rt::media {
using compression::View;
using compression::check;
using compression::little;
using compression::octet;
struct Unavailable {};
struct Format {
    size_t rate, channels, bits;
};
std::string frames(Format, View);
std::string samples(Format, View, size_t limit, size_t maxBlock);
std::string pixels(size_t codec, size_t width, size_t height, View);
std::string compress(size_t codec, size_t width, size_t height, View);
std::string synthesize(size_t channels, const std::vector<View>& packets);
std::string analyze(View);
} // namespace hap::rt::media
