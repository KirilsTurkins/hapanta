#include "artifact/trust.hpp"

namespace hap::artifact {
// This developer compiler currently has no publisher certificate
// provider. Reject signed inputs even in explicit unsigned development
// mode. That switch authorizes only the distinct unsigned envelope.
Bytes sign(View, std::string_view) {
    throw std::invalid_argument("publisher signing is not yet available on this host");
}
Signer authenticate(View, View) {
    throw std::invalid_argument("cannot verify publisher signatures on this host");
}
} // namespace hap::artifact
