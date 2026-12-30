#include "media/codec.hpp"
#include "standard/data/providers.hpp"
#ifdef _WIN32
#include "media/windows.hpp"
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#else
#include "platform/posix/legacy_checksum.hpp"
#endif

namespace hap::rt::lib {
namespace {
template <class Operation> V mediaResult(Operation op) {
    try {
        return op();
    } catch (compression::Invalid&) {
        return invalid();
    } catch (compression::Limit&) {
        return outcome("limit");
    } catch (media::Unavailable&) {
        return outcome("unavailable");
    }
}
media::Format format(const V& options) {
    return {count(field(options, "rate")), count(field(options, "channels")), count(field(options, "bits"))};
}
std::string digest(media::View input) {
    std::string hash(16, 0);
#ifdef _WIN32
    media::check(input.size() <= ULONG_MAX);
    if (BCryptHash(BCRYPT_MD5_ALG_HANDLE, nullptr, 0,
                   reinterpret_cast<PUCHAR>(const_cast<char*>(input.data())), ULONG(input.size()),
                   reinterpret_cast<PUCHAR>(hash.data()), 16) < 0)
        throw media::Unavailable{};
#else
    digest_impl::digest<digest_impl::Md5>({reinterpret_cast<const uint8_t*>(input.data()), input.size()},
                                          reinterpret_cast<uint8_t*>(hash.data()));
#endif
    return hash;
}
} // namespace
#ifdef _WIN32
HAP_STD(imaging,Pixels){
    return mediaResult([&] {
        return tag("bytes", bytes(media::pixels(count(field(a, "codec")), count(field(a, "width")),
                                                count(field(a, "height")), octet_view(b))));
    });
}
HAP_STD(imaging,Compress){
    return mediaResult([&] {
        return tag("bytes", bytes(media::compress(count(field(a, "codec")), count(field(a, "width")),
                                                  count(field(a, "height")), octet_view(b))));
    });
}
#endif
HAP_STD(flac,Frames){
    return mediaResult([&] {
        auto pcm = octet_view(b);
        return tag("stream",
                   record({{"frames", bytes(media::frames(format(a), pcm))}, {"md5", bytes(digest(pcm))}}));
    });
}
HAP_STD(flac,Samples){
    return mediaResult([&] {
        auto pcm =
            media::samples(format(a), octet_view(b), count(field(a, "limit")), count(field(a, "maximum")));
        auto hash = octets(field(a, "md5"));
        media::check(hash == std::string(16, 0) || hash == digest(pcm));
        return tag("bytes", bytes(pcm));
    });
}
#ifdef _WIN32
HAP_STD(opus,Analyze){
    return mediaResult([&] { return tag("bytes", bytes(media::analyze(octet_view(b)))); });
}
HAP_STD(opus,Synthesize){
    return mediaResult([&] {
        auto packets = items(b);
        std::vector<media::View> views;
        for (auto& packet : packets)
            views.push_back(octet_view(packet));
        auto channels = count(a);
        media::check(channels == 1 || channels == 2);
        return tag("bytes", bytes(media::synthesize(channels, views)));
    });
}
#endif
} // namespace hap::rt::lib
