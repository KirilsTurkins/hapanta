#ifndef HAPANTA_ABI_H
#define HAPANTA_ABI_H

#include "detail/calling.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Native code. Declare a symbol with its exact type, for example
   extern hapanta_f32_map hapanta_Length;
   The output is disjoint from all inputs. A monad takes NULL on the left.
   A scalar-left / vector-right equation reads exactly one left element.
   For a sum the output holds one element, including when n is zero.
   For a window of width w the output has max(n-w+1, 0) elements. */
typedef void HAPANTA_CALL hapanta_f32_map(const float*, const float*, float*, size_t n);
typedef void HAPANTA_CALL hapanta_f64_map(const double*, const double*, double*, size_t n);

/* A fixed-cell transformation. Read cells * input_bytes and write
   cells * output_bytes. Widths come from the equation and are shown
   by kernels --ir. The spans are disjoint and can be unaligned.
   Both pointers may be NULL when cells is zero. Return zero on success.
   A digit packer returns the one-based offset of the first invalid input
   byte. Only complete preceding output cells have then been written. */
typedef size_t HAPANTA_CALL hapanta_byte_map(const uint8_t* input, uint8_t* output, size_t cells);

/* Typed seeded folds and scans. The seed addresses one state, input
   addresses n elements, and the disjoint output holds one state for a
   fold or n for a scan. The --ir listing gives both scalar types.
   n must be below 2^48. Zero status means success. On failure, the
   upper bits (status >> 16) give the first failing input index. The
   low 16 bits give the step number plus one. Discard failed output. */
typedef uint64_t HAPANTA_CALL hapanta_recurrence(const void* seed, const void* input, void* output, size_t n);

/* A scalar step repeated over a vector. steps is the left argument
   (0..INT64_MAX). Zero steps copy the input, preserving all bits.
   Exact in-place operation is supported. Otherwise the arrays are
   disjoint. Both pointers may be NULL when n is zero. */
typedef void HAPANTA_CALL hapanta_f32_iteration(size_t steps, const float*, float*, size_t n);
typedef void HAPANTA_CALL hapanta_f64_iteration(size_t steps, const double*, double*, size_t n);

/* Optional parallel entry hp_partition_hapanta_NAME for floating maps
   and windows. The local input span includes a window's right halo.
   The final size is the number of outputs across all partitions and
   serves only as a cache hint. All memory bounds come from local_n. */
typedef void HAPANTA_CALL hapanta_f32_partition(const float*, const float*, float*, size_t local_n,
                                                size_t total_outputs);
typedef void HAPANTA_CALL hapanta_f64_partition(const double*, const double*, double*, size_t local_n,
                                                size_t total_outputs);

/* Minimum or maximum. Zero means one result was written. An empty
   vector returns one without reading the operands or writing a result. */
typedef uint64_t HAPANTA_CALL hapanta_f32_extreme(const float*, const float*, float*, size_t n);
typedef uint64_t HAPANTA_CALL hapanta_f64_extreme(const double*, const double*, double*, size_t n);

/* Stable filter. The first pointer addresses a single threshold. Reserve
   n output elements. Only the returned prefix contains selected data.
   A filter followed by length (count) uses the same signature with a
   NULL output. The return value is the count in both cases. */
typedef size_t HAPANTA_CALL hapanta_f32_filter(const float*, const float*, float*, size_t n);
typedef size_t HAPANTA_CALL hapanta_f64_filter(const double*, const double*, double*, size_t n);
typedef size_t HAPANTA_CALL hapanta_i32_filter(const int32_t*, const int32_t*, int32_t*, size_t n);

/* Row-major matrices. dims = {rows, inner, columns}. */
typedef void HAPANTA_CALL hapanta_f32_matrix(const float*, const float*, float*, const size_t* dims);
typedef void HAPANTA_CALL hapanta_f64_matrix(const double*, const double*, double*, const size_t* dims);

/* Ordered sums and scans down rows. dims = {rows, columns}.
   A leading-axis sum writes columns elements, a final-axis sum
   (+/@1) writes rows elements. A scan writes rows*columns.
   A one-input equation uses NULL for the first pointer. */
typedef void HAPANTA_CALL hapanta_f32_axis(const float*, const float*, float*, const size_t* dims);
typedef void HAPANTA_CALL hapanta_f64_axis(const double*, const double*, double*, const size_t* dims);

/* n < 2^48. On success the status is zero. Otherwise the low 16 bits
   identify a checked operation, and status >> 16 is its element index.
   A map encodes IR term tN as N+1 in this object's own --ir listing.
   Optimization may change term numbers. A sum or scan uses code 1.
   Do not consume any output after a checked failure. Checked folds
   use a null left pointer and write one element, scans write n. */
typedef uint64_t HAPANTA_CALL hapanta_i32_map(const int32_t*, const int32_t*, int32_t*, size_t n);

/* The linked application must validate the local profile before calling
   a numerical entry point. The C++ native.hpp header provides this check. */
const uint8_t* HAPANTA_CALL hapanta_requirements(void);

#ifdef __cplusplus
}
#endif
#endif
