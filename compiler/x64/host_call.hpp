#pragma once

#include <cstddef>
#include <stdexcept>

namespace hap::x64::host_call {
// Generated application code calls C++ functions that can throw. The
// register set must agree with the platform unwinder. This is separate
// from the stable, four-register ABI of nonthrowing arithmetic kernels.
#ifdef _WIN32
inline constexpr unsigned registers[]{1, 2, 8, 9}; // RCX, RDX, R8, R9
inline constexpr bool sysv = false;
#else
inline constexpr unsigned registers[]{7, 6, 2, 1, 8, 9}; // RDI, RSI, RDX, RCX, R8, R9
inline constexpr bool sysv = true;
#endif
constexpr bool on_stack(unsigned index) {
    return index >= (sysv ? 6u : 4u);
}
constexpr unsigned slot(unsigned index) {
    if (!on_stack(index))
        throw std::logic_error("argument belongs in a register");
    return (index - (sysv ? 6u : 0u)) * 8;
}
// R10 stages stack arguments. It is never an argument register.
constexpr unsigned destination(unsigned index) {
    return on_stack(index) ? 10u : registers[index];
}
} // namespace hap::x64::host_call
