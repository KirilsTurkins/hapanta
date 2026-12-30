# Design for fast code without exposing the machine

[Library](../README.md) · [Maintenance](README.md) · [Current optimizations](../../implementation/optimizations.md) · [Destination builds](../../implementation/host.md)

Keep public contracts independent of the instruction set. Compile the exact selected source for the destination with Hapanta's own backend. The library should expose enough mathematics, shape and ownership information for a safe optimization, and remain useful when the optimization does not apply. This page proposes evidence requirements. It makes no new benchmark claims.

[Inspect generated code](#check-a-source-change-against-the-generated-code) · [Review one family](#optimization-review-by-family) · [Choose measurements](#measurements-to-require)

## Separate what callers know from what a compiler can prove

| Information | Stable public obligation | Private local decision |
| --- | --- | --- |
| Cells | Consumed axes, remaining frames, agreement and result forms | Tile shape, axis traversal when independent, packing, contiguous shortcuts |
| Numeric result | Exactness, checked faults, ordered versus pairwise evaluation, explicit `Fma` | Instruction selection, fallback routine, lane width, independent accumulators |
| Storage | Immutable value, observable element identity and lifetime | Box elimination, structure of arrays, bit masks, sharing, copies and destination reuse |
| Collection | Key equivalence, tie policy, enumeration and duplicate handling | Linear scan, hash table, sorted index, dense buckets or partitioning |
| Request | Order of visible effects, bound on concurrent work, cancellation and ownership | Blocking call, suspension, worker choice and buffer pooling |
| Native call | Validated descriptor, access direction, owner, layout constraints and fault reporting | Internal representation and per-target calling convention |

A shape prediction alone cannot justify a result rewrite. Value equivalence needs checked equations, verified primitive semantics or a trusted implementation of the exact selected contract. A mathematical law used for documentation is not automatically a compiler proof. A provider with observable effects cannot masquerade as a pure kernel.

## The cost of returning the wrong thing

For one million `f32` values and width 31, `std.array.Windows` describes 999,970 rows. A fully expanded dense result has 30,999,070 slots, or **123,996,280 payload bytes** excluding descriptors and indices. A consumer asking only for the sum in each window needs 999,970 results, or **3,999,880 payload bytes**. These are size calculations. They say nothing about time or the actual allocations of a particular build.

```hapanta
Moving xs∷f32[·] ← +/@1 31 std.array.Windows xs
```

A compiler that sees the checked definition can derive `xs[i+t]` for window `i` and offset `t`. Each starting position is independent. Process multiple starts in parallel and keep the original ordered additions inside each start. No need to store all indices or windows when the intermediate does not escape. If the windows are also returned, preserve their observable contents and lifetime.

A running float sum that subtracts an outgoing element can round differently. A checked integer version has to preserve the earliest overflowing prefix even when the final sum fits. An exact integer version can use stronger algebraic identities with the required resource and fault bounds. The [existing matcher](../../implementation/simd.md#optimizing-a-library-without-recognizing-its-name) already distinguishes the checked body from the name of its author.

## Check a source change against the generated code

A library refactor can preserve every result and still hide a useful equation from the compiler. These checks cover examples in the installed source.

| Source | Why the shape of the equation matters | Regression check |
| --- | --- | --- |
| [Exact rolling totals](../../../library/packages/core/arrays/array.hap) | With a leading zero, prefix positions `i` and `i + width` give one window total by subtraction. Widen fixed integers before the scan. The result keeps the input axis. | [Direct sums](../../../compiler/tests/app/workflow_vectors_test.go) over empty, partial and complete windows, together with [axis and width cases](../../../library/tests/cases/math/statistics.hap). |
| [Hex, Base64 and Base64Url](../../../library/packages/core/bytes/bytes.hap) | Keep the alphabet constant inside each row equation and the tail calculation visible in the enclosing verb. The [block proof](../../../compiler/transform/text_blocks.cpp) checks the layout for every possible remainder before selecting the fast path. | [Block tests](../../../compiler/tests/app/block_text_test.go) require three `hp_block_text` calls across the three installed encoders. They also change the padding, digit count and input order to check that an invalid proof falls back. |
| [XML documents](../../../library/packages/formats/xml/scan.hap) | Scan structural bytes with a fixed-width state. Use stable grades to pair opening and closing tags at the same depth. When all descendants share a namespace scope, classify exact token pairs, decode them once and recover parents by an exclusive scan at each level. Otherwise follow a scope stack. Group children by their parent once and preserve the original bytes. | [Document comparisons](../../../compiler/tests/app/xml_test.go) check spans, Unicode text, scope and order. The [XML cases](../../../library/tests/cases/formats/xml.hap) check limits and typed binding. |
| [JSON cursors](../../../library/packages/formats/json/document.hap) | Pair openings, commas and closings once, then index the decoded names in each object. A dense table maps token positions to containers for many small objects. Sparse documents retain just the opening positions. Both representations share the original bytes. | [Cursor tests](../../../compiler/tests/app/documents_test.go) check for prepared lookup equations and compare direct selection with enumeration, including escaped keys and empty containers next to nonempty ones. |

The [percent, form and display-string encoders](../../../library/packages/text/escaping/triplets.hap) keep the octet alphabet and escape rule visible to the [expansion pass](../../../compiler/transform/expansion.cpp). A byte has only 256 possible values. The compiler can prepare every output once and write the final text in a single allocation. Passing the alphabet as an opaque parameter can prevent this specialization. The [Structured Field checks](../../../compiler/tests/app/structured_fields_test.go) compare both execution modes and require the optimized expansion.

Use `ctest --preset verify -R '^(block_text|standard[.]workflows([.]vectors|[.]reference)?)$'` after staging the installed library. The reference test is present when `HAP_TEST_REFERENCE_STDLIB` is enabled. These are structural and behavioral checks. Use the [measurement workflow](../../../tools/benchmarker/README.md#measurement-protocol) for timing.

## Optimization review by family

| Composition | What becomes possible | What disproves the shortcut |
| --- | --- | --- |
| `Fill` then projection or pointwise work | Retain a scalar and map addresses, avoid a repeated buffer | Observable mutation, a missing shape check, an escaping incompatible layout |
| `At` after a checked range | Eliminate a redundant bounds comparison | A replaced index, different negative-index rule or nonmatching length |
| `Gather` followed by a fold | Read selected values into the specified accumulator | Interleaving a later invalid index with earlier arithmetic changes which error wins |
| `GroupBy` then per-group exact total | Compute ordered group IDs once, retain only keys and accumulators | A consumer also uses rows, or reordered arithmetic changes fault priority across groups |
| `Join` on repeated lookup snapshots | Reuse a validated index or project only referenced fields | Changed snapshot, selector or duplicate policy. Skipping validation on empty left input loses a required error. |
| Mask, stable grade, short prefix | Stable bounded selection when indices and ties are preserved | Repeated keys, NaNs, signed zeros or a downstream full ordering that cannot be reconstructed |
| Byte input, text decode, line fold | Bounded incremental decoding with reusable buffers | Breaking a scalar across chunks, consuming past stop or exposing a borrowed buffer |
| `Map` then `Batch` over a source | Fuse pure transforms into a bounded batch | Extra pulls, different partial-batch errors or outliving the source |
| Pure policy supplied in a package record | Specialize the known verb at a call site and inline its cell | An unbounded variant explosion or dynamic choice that violates the selected contract |
| Request builder immediately performed | Direct call with a scoped cleanup path | Reordering a read across validation, repeating a write or closing before child work ends |

## Cost model to review before release

The following are proposed engineering targets. Only explicit semantic bounds such as an output count, admission limit or maximum pull count become caller guarantees. State when comparing elements has nonconstant cost, especially for exact integers, large keys and text.

| Operation | Baseline target | Challenge case |
| --- | --- | --- |
| `At` on a dense vector | Constant coordinate work | A view with a nonunit stride, an empty vector, a negative index |
| `Windows` consumed by a fold | Auxiliary space independent of the expanded window matrix | Escaping windows, width zero, tail packs, width larger than the input |
| Map build and lookup join | Expected linear build and traversal in row counts for bounded keys, explicit collision defense | All keys equal, hostile collisions, long common prefixes, a duplicate at the end |
| `GroupBy` with materialized rows | Proportional to rows plus distinct keys aside from key costs and payloads | One enormous group, one group per row, unequal nested records |
| UTF-8 conversion and literal splitting | Linear in input plus output with bounded decoder state | Long common prefixes, invalid final sequence, combining marks, pathological separators |
| `DecodeWithin` | Bound input, depth, inspected values and numeric digits before expanding work | Deep alternatives, huge integers, empty nested axes, many tiny escaped keys |
| `FoldUntil` | One live state plus current item and bounded source buffers | A retained snapshot, an oversized line and immediate stop |
| `EachBounded` | At most the specified number of live children plus ordered output | Slow first job, tiny later jobs and parent cancellation |

A promise to accept arbitrary precision cannot coexist with an undocumented conversion to machine integers. A promise to stream cannot rely on loading an entire file. When the input or output itself is unbounded, expose an explicit bound or publish the materialization cost.

## Framework performance obligations

Measure complete applications as well as kernels. A system that decodes the same payload three times or constructs a control for every row can spend more time on those choices than on the arithmetic. Decisions below preserve the application contract when specializing for a destination.

| Workload | Permitted optimization | What must remain observable |
| --- | --- | --- |
| Route vector and permissions | Build a prefix index and prebind path fields for a known set of routes. Share a compiled contract with the client codec. | Identical ambiguity rejection and access decision. Check fresh identities and resource rights on every request. |
| JSON and CSV | Scan blocks for structural bytes using the selected vector width. Decode straight to validated columns or records. | First malformed offset, quote and carry state, byte and depth limits, exact values and empty extents. Never read beyond the admitted buffer. |
| Typed query | Project only needed fields, use a verified index, pass supported comparisons to the engine and process returned pages as arrays. | Same order, equality, null handling, consistency, bounds and errors. Reject a collation that changes matching. |
| Transaction with outbox | Prepare statements and reuse descriptors within an admitted session. Batch independent acknowledgements after durability. | One conditional change, receipt and outbox per successful intention. No early acknowledgement, hidden retry, reordered effect or session state leak. |
| Rendered UI | Reconcile by stable keys, reuse measured text, redraw changed regions and materialize the visible table range plus bounded overscan. | Same logical rows, focus, selection, reading order, edit state, event count and completion checks. No request in a draw pass. |
| Native preview | Specialize `Revise` and a projection of remaining capacity using shape proofs and local SIMD. | Depot identity, exact integer laws, snapshot preservation and invalid-input precedence. Do not elide server validation. |
| Import and jobs | Decode bounded chunks, fuse pure array transforms and coordinate one budget across I/O and numerical workers. | No extra pull, no unbounded reorder queue, stable output order and accurate checkpoint or lease outcome. |

Give the first complete edition repeatable workloads and report distributions. Use the same datasets, cache state, worker limits, external services and response checks across host variants.

- **Service.** Test an empty route set, one route and a large generated set. Separate admission, authorization, decode, handler, transaction and send times. Report throughput, tail latency, rejected work, allocations per request and peak buffered bytes. Turn one client into a slow reader and measure unrelated clients.
- **Desktop.** Measure startup to first interactive frame, input to accessible and visible feedback, first scroll and editing during a pending save. Vary logical rows from zero to one million at a fixed viewport. Record materialized controls, overscan, retained model storage and frame latency. An array may occupy space proportional to row count. The visible control tree must remain bounded by the viewport.
- **Worker and import.** Hold batch, byte and concurrency limits fixed while increasing total input. Report bytes per second, oldest queued job, retry counts, maximum resident state, duplicate outcomes and recovery time after forced interruption. Include one pathological overlarge row.
- **Deployment.** Compare reachable sources, object sections, imported host libraries, assets, open handles and background threads for `service`, `desktop` and `dispatch`. No renderer in a headless service. No listener or database in a local counter. No production fixtures in any of them.

A size or speed claim needs a measured baseline for its host and a behavioral comparison. These workloads are proposed tests. They provide no benchmark result for a future framework.

## Specialization and fallback

Start with reusable bodies for symbolic extents. Specialize known forms, layout facts, key selectors and a small set of demonstrated useful constants. Set a local code size and compile-time budget. A new customer ID, path, arbitrary dimension or record value must not require a separate binary variant. Keep a general path when a shape or layout is dynamic. No runtime JIT is implied.

Each optional kernel needs a reference domain, legal input range, alias assumptions, CPU and OS requirements, order, effect and failure equivalence, a way to disable the variant and a verified fallback or a precise unsupported-profile error. A floating routine cannot silently contract multiply and add. An accelerator transfer, external library or extra thread pool has a cost and a lifetime. Qualify those independently. Avoid multiplying application concurrency by a full numerical worker team per request.

Share source and contracts across destinations. Keep the [release lock, local receipt and tuning record](../../implementation/host.md#reuse-and-invalidation) separate. Never express a feature through public names such as an AVX-only sum. A source-package change invalidates specializations that consulted the old body, even when the public form is unchanged.

## Measurements to require

1. Compare against a simple reference and an independent implementation over identical inputs. Validate value, shape, tag, first logical fault and observable request trace **before timing**. Exercise the smallest and largest supported layouts, zero sizes, odd tails, offset views, cold paths and contention.
2. Measure warm kernels separately from whole calls, construction, provider time and end-to-end applications. Include allocation volume, retained memory, code size, time to compile and time to first useful result. Record worker limits, CPU, OS, data sizes, compiler flags, warm-up, sample distribution and a consumable checksum.
3. For a comparison with optimized C or C++, require equivalent widths, overflow behavior, numerical order, allocation, data preparation, validation, execution domain and worker budget. Retain slower cases and independent reproductions. Faster code on one workload earns a claim for that workload only.
4. Archive a representative object inspection and a structural explanation of the selected rule. Run fallback and optimized bodies under identical tests. A wider instruction or fewer instructions alone cannot qualify a release.
