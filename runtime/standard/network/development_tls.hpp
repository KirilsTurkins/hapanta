#pragma once
#include "standard/desktop/windows.hpp"
#include <ncrypt.h>
#include <wincrypt.h>

namespace hap::rt::lib::net {
struct DevelopmentKey {
    NCRYPT_KEY_HANDLE handle{};
    DevelopmentKey() = default;
    DevelopmentKey(const DevelopmentKey&) = delete;
    ~DevelopmentKey();
    PCCERT_CONTEXT localhost_certificate(unsigned hours = 24);
};
} // namespace hap::rt::lib::net
