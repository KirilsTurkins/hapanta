# Native interoperability

The Windows x64 kernel profile exports selected pure computations through a C-compatible buffer interface. A language verb can accept rich descriptors, perform dispatch and return nested values. A raw entry has a fixed signature and assumes that its caller has already established the declared shapes, capacities and types. Only a supported lowering can create that entry.

## Forming a kernel object

Kernel mode takes pure equations, with one definition per kernel name. A shared equation marked `⇐` requests an exported symbol prefixed `hapanta_`. Private equations can supply helpers. At least one supported shared equation is required. Request equations, ordinary script statements and an export that cannot be represented by the native kernel interface are errors in this mode.

```hapanta kernels
x∷f32 Length y∷f32 ⇐ √ (×⍨ x) + ×⍨ y
x∷i32 Add y∷i32 ⇐ x + y
```

For example, `hapanta kernels geometry.hap -o geometry.obj --ir` creates a COFF object and prints the lowering. The file `include/hapanta/abi.h` supplies function types. The declarations corresponding to these two equations are as follows.

```cpp
#include <hapanta/native.hpp>

extern "C" {
    hapanta_f32_map hapanta_Length;
    hapanta_i32_map hapanta_Add;
}
```

Each type is a function type. Its name alone does not declare the generated symbol. An embedding must use the exact function type for that entry, including the return type. The object defines the shared `hapanta_requirements` symbol. Link a single generated kernel object into one host image in this profile. Put the required shared equations in the same submission.

## Execution domain and floating environment

The host must validate the linked object's requirements before invoking its numerical entries. The execution domain includes the local processor affinity mask and the instruction features the compiler selected. It must remain valid during the batch. The C++ support in `include/hapanta/native.hpp` provides `hap::native::compatible()` and a scoped `hap::native::Context`.

Construct a context on each calling thread around the batch. A failed compatibility check prevents entry. On success the context establishes the required floating environment, using MXCSR `0x1f80` in this profile, and restores the previous state when the context ends. A change to the domain calls for revalidation or recompilation. An object specialized for one machine cannot be assumed usable on a second machine.

## Buffer contract

The native caller owns the buffers and checks extents, size arithmetic, capacity, alignment appropriate to the declared element type and the lifetime of every accessed span. Numeric arrays use row-major order. Arguments are counts of elements unless the entry explicitly counts fixed cells. Shapes with labels have no separate label buffer. The export fixes the interpretation of each dimension.

For ordinary maps the parameters are the left input, the right input, the output and an element count `n`. A monad takes a null left pointer. A scalar-left entry reads one left element. A vector-left entry reads `n`. Use output disjoint from all inputs, except for the exact in-place permission on the iteration entries below. Partial overlap is invalid. The caller must distinguish a null pointer expressly allowed by an entry from an unallocated required buffer.

```cpp
void measure() {
    hap::native::Context context;
    float x[] = {3, 5, 8};
    float y[] = {4, 12, 15};
    float lengths[3] = {};
    hapanta_Length(x, y, lengths, 3);
    // lengths now contains 5, 13 and 17.
}
```

The result ranks in source determine output capacity. A reduction does not need a full vector destination. A window does not produce a partial last answer. A filter may select every input element.

## Floating maps, folds and filters

In the following table `T` in a type name stands for `f32` or `f64`. Use `float` or `double` respectively. Each operation has an exact C signature in the ABI header.

| Family | Input and output contract | Return |
| --- | --- | --- |
| `hapanta_T_map` | A map writes `n` elements. A sum writes one, including for zero input. A window of width `w` writes `max(0,n-w+1)`. | No status |
| `hapanta_T_extreme` | Minimum or maximum writes one element for nonempty input. At zero length it reads no elements and leaves the output untouched. | 0 on success, 1 for empty input |
| `hapanta_T_filter` | One threshold on the left. Reserve `n` output elements for a stable filter. A count-only export uses null output. | Number selected |
| `hapanta_T_iteration` | Count by value, input, output, length. Repeat a scalar transformation on each element. | No status |

A filter result occupies just the returned prefix. The tail has no specified contents. The same filter or count convention applies to `hapanta_i32_filter`. An extreme returning status one reports lack of a result, independently of any previous contents of the destination.

For iteration, `steps` must be in the inclusive range zero through `INT64_MAX`. Input and output may be exactly the same span or disjoint. With zero steps the output is a bit-preserving copy. With zero length both array pointers may be null.

## Matrices and partitions

A `hapanta_T_matrix` entry receives three element pointers and a pointer to three `size_t` values in order `{m, k, n}`. The left input has `m × k` elements, the right input `k × n` and the output `m × n`. The [contraction rules](22-products.md) specify the reduction order. A zero inner length can still require nonzero output capacity.

For `hapanta_T_axis` the final pointer gives `{rows, columns}`. A leading-axis sum writes one element per column. A final-axis sum writes one per row. A scan writes `rows × columns` elements. A monadic entry uses null left input.

Floating maps and fixed windows can supply a partition entry named `hp_partition_hapanta_NAME`. Its first four arguments use the local span. A final `size_t` gives the total number of outputs across partitions as a cache hint. It grants no additional access. Each worker owns a disjoint output range. For a width-three window, a worker writing four consecutive outputs requires six local input elements beginning at the first start. The next worker can read the two boundary elements again. The ordinary four-argument entry still handles complete arrays.

## Checked integer and recurrence status

`hapanta_i32_map` returns an unsigned 64-bit status. The count must be less than `2^48`. Zero means success. On failure discard the output, including any prefix, and separate the fields as follows.

```cpp
const auto status = hapanta_Add(a, b, out, n);
if (status != 0) {
    const auto index = status >> 16;
    const auto code = status & 0xffffu;
    // Report the index and code from this exact object.
}
```

The high bits give the zero-based failing input position. A checked sum or scan uses code one. For a checked map, code `N + 1` identifies term `tN` of this object's intermediate representation. Optimization can change term numbering. Use the listing from the same translation. For `a = {1, INT32_MAX, 3}` and `b = {2, 1, 1}` the example fails on the addition at index one.

`hapanta_recurrence` takes the address of one seed state, an input of `n` elements, disjoint output and the count. The listing gives the element and state representations. A fold writes one final state. A scan writes `n` post-step states. The count bound and failure-index encoding are the same as for checked maps. The low bits identify the one-based step in the recurrence. Discard failed output.

## Fixed byte cells

`hapanta_byte_map` takes a byte input pointer, a disjoint byte output pointer and a count of **cells**. Read the input and output widths from the compiled equation. For `c` cells and widths `i` and `o` bytes, the required spans are `c × i` and `c × o` bytes respectively. Unaligned byte spans are permitted. Both pointers may be null for zero cells.

A zero return means success. A digit packer with an invalid input byte returns that byte's one-based offset from the beginning of the input. Only complete preceding output cells have been written. This is a byte offset, unlike the packed status of a checked integer map. For input width four and a return of six, the bad byte lies in the second cell and only the first output cell is complete.
