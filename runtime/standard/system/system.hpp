#pragma once

#include "common/host_calls.hpp"
#include "standard/data/library.hpp"

namespace hap::rt::lib {
// The generated host adapter borrows this memory for one synchronous
// call. The resource controls the address, size and lifetime.
using SystemCall = int32_t (*)(void* handle, void* buffer, uint32_t capacity, uint32_t* done);
struct SystemPort : Opaque {
    virtual V dispatch(const host::Import&, SystemCall, const V& argument) = 0;
};
} // namespace hap::rt::lib
