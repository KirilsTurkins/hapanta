#pragma once
#include <cstdint>
#ifndef __aarch64__
#include <xmmintrin.h>
#endif

namespace hap::native::detail {
#ifdef __aarch64__
using FPControl = uint64_t;
inline constexpr FPControl default_fp_control = 0;
inline FPControl fp_control() {
    FPControl value;
    asm volatile("mrs %0, fpcr" : "=r"(value));
    return value;
}
inline void set_fp_control(FPControl value) {
    asm volatile("msr fpcr, %0" : : "r"(value) : "memory");
}
#else
using FPControl = unsigned;
inline constexpr FPControl default_fp_control = 0x1f80;
inline FPControl fp_control() {
    return _mm_getcsr();
}
inline void set_fp_control(FPControl value) {
    _mm_setcsr(value);
}
#endif
} // namespace hap::native::detail
