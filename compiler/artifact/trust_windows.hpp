#pragma once

#include "artifact/trust.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincrypt.h>

// Platform adapter. The release API always uses the current Windows
// trust engine. No release field or CLI flag can choose its own roots.
namespace hap::artifact::certificates {
Signer authenticate(View body, View detached, HCERTCHAINENGINE engine);
Bytes sign(View body, PCCERT_CONTEXT leaf, HCERTCHAINENGINE engine);
} // namespace hap::artifact::certificates
