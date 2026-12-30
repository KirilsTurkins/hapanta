#include "standard/security/crypto.hpp"
#include "standard/security/curves.hpp"
#include "standard/security/security.hpp"

namespace hap::rt::lib {
namespace {
struct Ephemeral final : Opaque {
    asymmetric::P256Key key;
};
} // namespace
HAP_STD(dtls,Generate) {
    (void)handle<Entropy>(a);
    auto local = std::make_shared<Ephemeral>();
    Bytes random(40), share(65);
    if (!random_bytes(random) || !local->key.generate(share))
        return outcome("unavailable");
    return tag("generated", record({{"key", resource(local)},
                                    {"share", crypto::output(std::move(share))},
                                    {"random", crypto::output(std::move(random))}}));
}
HAP_STD(dtls,Agree) {
    const auto local = handle<Ephemeral>(a);
    Bytes shared(32);
    if (!local->key.agree(crypto::input(b), shared))
        return invalid();
    return tag("bytes", crypto::output(std::move(shared)));
}
} // namespace hap::rt::lib
