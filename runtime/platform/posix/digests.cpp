#include "common/byte_pair.hpp"
#include "platform/posix/legacy_checksum.hpp"
#include "standard/security/crypto.hpp"

namespace hap::rt::lib {
namespace {
using namespace digest_impl;

template <class Hash> V digest_value(crypto::Input bytes) {
    Bytes out(Hash::width);
    digest_impl::digest<Hash>(bytes, out.data());
    return tag("bytes", crypto::output(std::move(out)));
}
template <class Hash> V mac_value(crypto::Input key, crypto::Input data) {
    Bytes out(Hash::width);
    digest_impl::mac<Hash>(key, data, out.data());
    return crypto::output(std::move(out));
}
void borrowed_mac(std::string_view key, std::string_view data, std::span<uint8_t, 32> out) {
    auto view = [](std::string_view s) {
        return crypto::Input(reinterpret_cast<const uint8_t*>(s.data()), s.size());
    };
    digest_impl::mac<Sha2<256>>(view(key), view(data), out.data());
}
} // namespace
extern "C" constinit const standard::BytePair hp_pair_crypto_Mac =
    standard::BytePair::output<32, borrowed_mac>();
HAP_STD(crypto,Mac){
    auto bytes = crypto::input(b);
    if (a.kind == Kind::u8)
        return mac_value<Sha2<256>>(crypto::input(a), bytes);
    const auto material = field(a, "key");
    auto key = crypto::input(material);
    const auto type = string(field(a, "hash"));
    if (type == "SHA1")
        return mac_value<Sha1>(key, bytes);
    if (type == "SHA256")
        return mac_value<Sha2<256>>(key, bytes);
    if (type == "SHA384")
        return mac_value<Sha2<384>>(key, bytes);
    require(type == "SHA512", "invalid digest");
    return mac_value<Sha2<512>>(key, bytes);
}
HAP_STD(crypto,Digest){
    auto bytes = crypto::input(b);
    switch (count(a)) {
    case 1:
        return digest_value<Sha1>(bytes);
    case 5:
        return digest_value<Md5>(bytes);
    case 256:
        return digest_value<Sha2<256>>(bytes);
    case 512:
        return digest_value<Sha2<512>>(bytes);
    default:
        throw std::invalid_argument("unsupported digest");
    }
}
} // namespace hap::rt::lib
