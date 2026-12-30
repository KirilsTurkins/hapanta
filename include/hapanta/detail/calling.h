#ifndef HAPANTA_DETAIL_CALLING_H
#define HAPANTA_DETAIL_CALLING_H

/* Leaf kernels use four register arguments and caller home space on x64.
   Application functions and runtime helpers use the platform ABI so that
   exceptions can cross them with the host unwinder's register set. */
#if !defined(_WIN32) && defined(__x86_64__)
#define HAPANTA_CALL __attribute__((ms_abi))
#else
#define HAPANTA_CALL
#endif
#endif
