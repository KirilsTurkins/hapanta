#pragma once

#include <hapanta/detail/receipt.hpp>

#if defined(_WIN64)
namespace hap::receipt {
// The marker only means that this compiler provisioned on this Windows
// installation. It contains no customer identity or publisher data.
inline Token issue() {
    DATA_BLOB data{sizeof(marker), reinterpret_cast<BYTE*>(const_cast<char*>(marker))};
    Blob sealed;
    if (!CryptProtectData(&data, nullptr, nullptr, nullptr, nullptr,
                          CRYPTPROTECT_LOCAL_MACHINE | CRYPTPROTECT_UI_FORBIDDEN, &sealed.value))
        throw std::runtime_error("local Windows receipt generation failed");
    Token result(sealed.value.pbData, sealed.value.pbData + sealed.value.cbData);
    if (!local(result))
        throw std::runtime_error("local Windows receipt did not verify");
    return result;
}
} // namespace hap::receipt
#endif
