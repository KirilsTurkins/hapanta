#pragma once
#include "media/codec.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wrl/client.h>
#pragma comment(lib, "ole32.lib")

namespace hap::rt::media {
using Microsoft::WRL::ComPtr;
struct Apartment {
    HRESULT status = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Apartment() {
        if (FAILED(status) && status != RPC_E_CHANGED_MODE)
            throw Unavailable{};
    }
    ~Apartment() {
        if (SUCCEEDED(status))
            CoUninitialize();
    }
};
inline void ensure(HRESULT result) {
    check(SUCCEEDED(result));
}
} // namespace hap::rt::media
