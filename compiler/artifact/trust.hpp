#pragma once

#include "artifact/bytes.hpp"

namespace hap::artifact {
// An empty fingerprint is never a publisher. Only explicit developer
// policy may admit an unsigned release, which has a distinct header.
struct Signer {
    std::string fingerprint;
    std::string thumbprint;
};

// Certificate selection is confined to the publishing user's Windows
// personal store. No private key bytes are read by the compiler.
Bytes sign(View body, std::string_view fingerprint);
Signer authenticate(View body, View detached);
} // namespace hap::artifact
