# Memory access

[All workloads](../../../README.md#workloads) · [Hapanta](memory.hap) · [C](memory.c) · [C++](memory.cpp) · [Rust](memory.rs) · [Go](memory.go) · [Java](Memory.java)

These cases change the order and dependencies of 32-bit reads and writes. The runner reuses the same fixture for each call and leaves caches alone. Working-set figures in the report include the rest of the process. The byte counts below describe just the data accessed by a workload.

| Case | Work | Small | Standard |
| --- | --- | ---: | ---: |
| [`stream`](#stream) | Sequential read | 65,536 words | 4,194,304 words |
| [`gather`](#gather) | Indexed read | 32,768 lookups | 1,048,576 lookups |
| [`walk`](#walk) | Dependent graph walk | 1,024 nodes | 16,384 nodes |
| [`scatter`](#scatter) | Permuted write | 32,768 words | 1,048,576 words |
| [`stride`](#stride) | Strided traversal | 65,536 words | 1,048,576 words |

## `stream`

Read the entire input in contiguous order. The small array holds 65,536 words (256 KiB) and the standard array holds 4,194,304 words (16 MiB). Each word contributes once. The largest possible sum is 532,676,608, which fits a signed 32-bit integer.

The contrast between the sizes helps expose changes in data locality. Repeated passes over the same array may benefit from caches. Dividing array size by elapsed time gives a useful payload rate, but actual traffic between memory and the CPU can differ.

**Worked example**  
Reading `[2, 7, 0, 5]` returns **14**.

## `gather`

Read one word for every index, following the original query order. Each index is drawn independently from `[0, n)`. Some addresses can occur more than once while others go untouched. Index generation is complete before timing. The timed function computes `sum(words[index[i]])`.

| Size | Words | Indices | Combined input |
| --- | ---: | ---: | ---: |
| Small | 32,768 | 32,768 | 256 KiB |
| Standard | 1,048,576 | 1,048,576 | 8 MiB |

Indices form a sequential stream, while data accesses are scattered. Independent queries permit several loads to be in flight. The [dependent graph walk](#walk) uses the result of one lookup as the next address. The two workloads have different data dependencies and work counts.

**Worked example**  
Words `[2, 7, 0, 5]` and indices `[3, 0, 3, 2]` select `[5, 2, 5, 0]`. The answer is **12**.

## `walk`

Measure a chain of indexed reads where each returned value chooses the next address. The generator shuffles all vertex IDs into one cycle, then places the successor of vertex `i` at `edges[i]`. Every vertex has exactly one predecessor and one successor.

| Size | Vertices | Hops |
| --- | ---: | ---: |
| Small | 1,024 | 773 |
| Standard | 16,384 | 12,293 |

Begin at vertex zero. Perform exactly `floor(3n / 4) + 5` successor lookups, then return the final vertex ID. The timed interval includes the iteration and dependent loads. Building the cycle and calculating the reference are outside it. The controller builds the inverse permutation and traverses the complementary distance in reverse. Unlike the [indexed read](#gather), a later lookup needs the previous answer.

**Worked example**  
For successors `[2, 3, 4, 0, 1]` the eight hops go through `0 → 2 → 4 → 1 → 3 → 0 → 2 → 4 → 1`. The answer is **1**.

## `scatter`

Write each source word into a shuffled destination using `dest[index[i]] = source[i]`. The source words are drawn from 0 through 127. The controller supplies an independent permutation of the positions, so every destination is written exactly once.

Construct the result and read it sequentially with repeating weights 1 through 16. The timed call includes the allocation, scattered writes and weighted read. The permutation makes the write order irregular while leaving the source stream contiguous.

**Worked example**  
Source `[2, 7, 0, 5]` and destinations `[3, 0, 2, 1]` produce `[7, 5, 0, 2]`. The weighted sum is `7 + 10 + 0 + 8`, or **25**.

## `stride`

Read `n` words in the order `(257 × i) mod n` for `i` from zero through `n − 1`. Each word is a signed 32-bit integer from 0 through 127. Both benchmark sizes are powers of two, so the odd stride visits every element exactly once.

The calculation includes address generation and the sum. The answer matches a sequential sum for these sizes. The access order tests cache locality and predictable index arithmetic without a second index stream.

**Worked example**  
For `[1, 2, 3, 4, 5]` the positions are 0, 2, 4, 1 and 3. The result is **15**.
