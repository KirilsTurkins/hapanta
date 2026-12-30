# The verified Hapanta application graph

[Implementation](README.md) · [Publishing](distribution.md) · [Launcher](launcher.md) · [Host requirements](host.md)

A `.hir` file is one complete application. Its high-level intermediate representation (HIR) retains the definitions needed to choose algorithms on the destination. Publishers resolve package searches and check the program. Readers validate the whole graph again, independently reconstruct the binding facts and authenticate standard definitions. A checked program can be specialized on any supported destination with a matching toolchain and the required providers.

## What the graph must remember

[Language terms](../../compiler/hir/terms.hpp) describe operations, arguments, patterns and ordered equations. A source reader produces the same operator vocabulary. Publication owns detached terms and [closed module edges](../../compiler/hir/module.hpp). The reader reconstructs these from bounded binary records without loading the source parser, scanning text for glyphs, reading a workspace or resolving package names.

### A closed program with open input sizes

| Part | Authoritative content | Derived again on the destination |
| --- | --- | --- |
| Release | Root entry, language semantics, standard edition, graph schema, exact module and resource identities | External requirements, target ABI, adapters and linked support |
| Modules | Canonical package identity, module identity, resolved references, visibility, trusted standard origin, dependency digests | Local layout and object names |
| Callable groups | Ordered equations, patterns, operand roles and arity, default cases, verb values, captures, self references, applications and continuations | Direct dispatch, specialization, tail calls and closure layout |
| Forms and laws | Scalar kind, rank when known, named axes, scoped extent variables, equality constraints, cell/frame semantics, parameter, result and reply obligations | Inferred facts, propagation, discharged guards and exact bounds |
| Expressions | Bound primitive identities, literal values, dependencies, ordered blocks, guards, returns, requests, case selection, observable fault sites | Region formation, alias, ownership and lifetime proofs, concrete native operations |
| Arrays | Maps, reductions, scans, projections, transposes, contractions, gather, selection, recurrence and iteration with their observable order and identity rules | Fused loops, direct or packed representation, strides, tiles, register allocation and vector width |
| Effects and data | Logical roles, required capabilities, explicitly named public resources, fields, tags and observable text | Actual authority, handles and provider bindings, launch record and placement |

Each import names an earlier `ModuleId` and one visible member. A `SiteId` numbers a statement, its name position or an expression in deterministic traversal order. Scope zero is the entry frame. A `SlotId` identifies a declaration independently of its spelling. Several equations may contribute to an overload group. A scoped link records each declaration, read, capture, recursive self-reference, contract, axis or bound extent. Source observers for diagnostics and language tooling have a separate lifetime.

The compiler binds the graph with hardware rewrites disabled. It verifies the transient checking IR, records provider use and discards that IR. The receiving verifier repeats this work and compares the claimed slot count and **every ordered edge**. It rebuilds the [declaration and read index](../../compiler/hir/module.cpp) locally. The local lowerer uses that index to select the original slot, including reads through nested closures and qualified names. Capture environments follow surviving first-read order. Sorting by spelling would couple closure layout to the publisher's choice of private names.

The language treats declared forms and laws as requirements. Inferred facts, sortedness, alias, range and overflow proofs, fixed call targets and fast-path eligibility must be proved again. The file supplies no proof flags that can disable a guard. A data-dependent operation retains its general meaning even when the publisher can predict a fast implementation on the development machine.

### Preserve the array language

Consider the [matrix benchmark](../../tools/benchmarker/suites/micro/matrix/matrix.hap). It flattens a transpose and applies weights repeating every 16 cells before summing. The local optimizer can prove that when the original height is divisible by 16, every element of an original row has the same weight. For row `r` and column `c`, `(c × height + r) mod 16` is then `r mod 16`. The [existing loop emitter](../../compiler/x64/loops/scans.hpp) tests the applicable conditions and can traverse the original rows directly. The current fast path also needs AVX2. Encoding either a mandatory transposed buffer or this particular loop would lose flexibility.

The graph preserves the sequence `transpose → ravel → periodic weights → multiply → sum`, the integer widths, potential faults, ordering and the relation between the shape and the weights. The local compiler can then prove this transformation, choose another, or safely evaluate the original expression. This is one reason to ship a single application graph across package boundaries. A library call with only its signature would hide the sequence.

[Argument forms](../specification/18-functions.md#when-argument-forms-are-checked) give a second test of the boundary. For a known single equation requiring `ℤ[row:m,col:n]`, packaging must reject a known `[row,item]` argument even in a skipped guard. A loaded table whose labels are unknown must retain an entry check, performed only when the call executes. `m` and `n` are independent, while a repeated variable imposes equality. A verb value must retain all still-possible cases and their order. A body with no declared parameter form gains no implicit `row` requirement. The importer must check the same obligations on the graph before accepting it, including branches it might later delete.

The same applies to [request reply laws](../specification/19-laws.md#request-reply-laws), integer overflow, signed zeros, NaNs, empty cells, masked-off arithmetic, first-fault order, recursion and early returns. A request value and the act of performing it are distinct. Neither packaging nor installation may run the application to find out which branch or provider it uses.

### A recognizer that crosses the release boundary

The [FMA example](distribution.md#a-small-counterexample) calls an ordinary [Hapanta definition](../../library/packages/math/numbers/number.hap). Its body checks widths and forms, then uses a two-term contraction with a typed coefficient of one. The [recognizer](../../compiler/transform/rounded.hpp) follows the resolved declaration, proves the selected guards, maps the three actual fields and even checks the spelling `1f32` or `1f64`. Keeping just the callee name, its result type or an ordinary multiply followed by an add would lose essential information.

The data dependencies for this call illustrate why the resolved equation group must cross the boundary.

```text
Caller equation
    parameter A, parameter B, declared f64 obligations
    U ← add(A, B)                               keep its rounding point
    R ← record(x = A, y = B, add = U)          preserve labels and evaluation order
    Z ← call(module M, equation group G, R)    exact bound reference
    result ← subtract(add(Z, A), B)            keep both rounding points

Module M, equation group G
    ordered width checks, faults and form results
    f32 case → contract([x, one.f32], [y, add])
    f64 case → contract([x, one.f64], [y, add])
```

The graph owns both definitions and preserves literal kind, exact value and precision, including a distinction between an explicitly typed literal and a contextual value where relevant. On the destination the matcher proves the one-coefficient rule from those values, the bound fields and the operation semantics. If the proof succeeds, choose a legal implementation of the fused operation. Otherwise retain the original checked call. Keep the programming language's original evaluation order for constructing the record, including any faults. The diagram does not authorize evaluating a subexpression early.

## Compiler responsibilities

| Component | Owned inputs and guarantees |
| --- | --- |
| [Workspace](../../compiler/workspace/bind.cpp) | Accept strictly parsed modules, remove source tests and references reachable only through tests, detach expressions and assign sites. It keeps all application root statements. |
| [Semantic resolution](../../compiler/semantics/passes.cpp) | Reconstruct lexical resolution and mandatory language checks. Record actual native references even for callbacks and unselected branches. |
| [Projection](../../compiler/release/project.cpp) | Replace private identities, discard locations and re-admit a public graph. Optionally collect a separate private map. |
| [Release reader](../../compiler/release/file.cpp) | Check envelope, signature policy, edition, directory, module lock, graph, entry and assets. Produce an owning `release::Application`. |
| [HIR admission](../../compiler/hir/program.cpp) | Accept an `Unchecked` graph and trusted standard authority. Validate structure and binding consistency. Only the binder or this verifier constructs a `hir::Program`. |
| [Local compiler](../../compiler/pipeline/local.cpp) | Combine checked definitions with the actual `LocalMachine`, local grants and resource bytes. Run the existing recognizers, IR verification, optimization, instruction selection and object generation. |
| [Launcher worker](../../compiler/worker/main.cpp) | Admit the exact supplied application and support archive, check approvals, provision and link. The worker cannot invoke an application as a verification step. |

### Enforce the split in the build

[The compiler targets](../../compiler/Targets.cmake) separate language terms, semantic checking, checked HIR, graph codec, projection, release admission, whole-program transformation and native compilation. [CMake checks the transitive link dependencies](../../cmake/CompilerBoundaries.cmake) at configure time. The release reader and publisher cannot acquire an x64 backend. The finalizer cannot acquire the source reader, package resolver, language service, driver, signing tool or developer launcher. Build-time dependencies that generate trusted metadata and runtime support are separate from libraries linked into a product.

The developer driver has access to both sets of components. A local `.hap` application uses the checked graph in memory, retaining private diagnostic locations. A file build can only take the release route after full admission. Source-only tooling can analyze incomplete statements through its [document model](../../compiler/analysis/document.hpp). Recovered editor trees cannot be published. Source tests, debug checkpoints and native kernel exports have their own entry modes.

## A single release file

The current format uses explicit little-endian integers and length-prefixed byte sequences. The file has no native C++ pointers, object dumps, process-local identifiers, compression dictionaries, serialized grants or target profiles. Strings are UTF-8. Resources may contain arbitrary bytes. Counts and byte lengths are unsigned 32-bit integers. SHA-256 digests occupy 32 raw bytes. The [bounded primitives](../../compiler/artifact/bytes.hpp) check lengths before advancing the cursor.

| Offset | Width | Field |
| ---: | ---: | --- |
| 0 | 8 | ASCII `HAPANTA` followed by byte `1A` |
| 8 | 4 | File format `2` |
| 12 | 4 | Graph revision `3` |
| 16 | 4 | Language revision as an unsigned integer, `1` for Hapanta 1 |
| 20 | 4 | Provider contract `1` |
| 24 | 4 | Signature flag, `0` for explicit development or `1` for a publisher release |
| 28 | 4 | Exactly three sections |
| 32 | 4 | Length of the signed region, from the magic through the last asset |
| 36 | 132 | Three directory entries, each with a four-byte tag, absolute offset, size and digest |
| 168 | Variable | Consecutive manifest, graph and resource sections |
| End of signed region | 32 | SHA-256 of the entire signed region |
| Next | Variable | Length-prefixed detached signature, empty for an unsigned development release |

Directory tags are `1`, `2` and `3` in order. Sections must be contiguous, fully consumed and within the signed region. The application identity is SHA-256 of the 132 directory bytes, including all three component digests. Re-signing identical components retains that identity. Installation checks the publisher and compiler separately. Content digests alone identify bytes and do not authenticate a publisher.

1. **Manifest.** Producer string (`Hapanta 1`), trusted edition digest, application ID, application version, one-byte entry and transactional-outbox flags, sorted required and optional role sets, dependency lock and combined publisher notices. Each module lock row contains its identity, optional exact library version and hash of its encoded body. The version is empty for local and standard modules. A release tag such as `v1.5` contributes the exact string `1.5`.
2. **Graph.** The [codec](../../compiler/release/graph.cpp) writes an ordered vector of length-delimited modules, a slot count and an ordered edge vector. A module begins with its identity and optional release version, then sorted alias-to-export links and an ordered block. Each semantic edge occupies 13 bytes for its kind and three IDs. Sites are assigned by traversal and cannot be supplied as arbitrary pointers.
3. **Resources.** Sorted names with a digest and length-prefixed content for each item. There are no extraction paths. The local application receives resources in the launch record.

A statement stores its kind, public and request flags, name key, left pattern, right pattern, value and body. A term starts with a one-byte kind plus one, followed by its operand role, kind-specific payload, labels and children. Zero represents an absent term, including the absent left argument of a monadic call. Separate [operator tables](../../compiler/hir/operations.hpp) identify primitives and modifiers. Changes to operation IDs or record layouts require an explicit revision. A numbered name uses 31 bits for its nonzero identity and one bit for the verb role. Zero introduces an explicit spelling. A numeric literal carries its form, bits and exact original numeric spelling. The decoder [checks all three](../../compiler/hir/values.cpp) to preserve arbitrary-precision values, rounding and typed constants.

| Enforced limit | Amount |
| --- | ---: |
| Entire file | 256 MiB |
| Manifest including lock | 8 MiB |
| Publisher notices | 4 MiB |
| Graph | 96 MiB |
| Resource section including headers | 128 MiB |
| Detached signature | 1 MiB |
| Modules or resources | 4,096 each |
| Statements or imports | 131,072 each |
| Terms | 1,048,576 |
| Binding edges | 2,097,152 |
| Expression depth and nested block depth | 256 and 64 |
| Operands or labels per expression | 65,536 each |
| Single literal, numeric spelling and ordinary identifier | 16 MiB, 65,536 bytes and 1,024 bytes |

The decoder also charges major allocations against a 512 MiB graph budget. [Structural validation](../../compiler/hir/verify.cpp) checks arity, roles, labels, statement placement, visibility, import order, versions and reachability before semantic visitors use the graph. The worker has independent process and time limits. Successful decoding alone grants no permission to compile or run.

Graph revision 3 preserves GPU placement on pure equations and data expressions. The statement flag bits are shared (1), request (2) and GPU (4). A term role byte encodes ordinary data (0), a verb (1) or a marked region (2). The decoder rejects unknown flags and checks placement before lowering. HIR carries no selected GPU, executable device bytes or driver references. The destination independently proves and specializes the marked operations.

### Dependencies and standard library

The lock names the resolved closure including reachable private definitions. The launcher cannot substitute another dependency, fetch package source, search the customer's workspace or silently upgrade a standard module. The root is last. Every imported module must be reachable and each member visible. The producer resolves the workspace lock before projection. All modules of a published package agree on the exact release version. The toolchain records its standard library digest once for the complete application. File format 2 and graph revision 3 require repacking older development artifacts.

[The edition builder](../../compiler/release/edition_index.cpp) reads the installed catalog inputs at toolchain build time. It records the native operation contract, direct adapter set, module identities, legal edges and statement fingerprints. Both compiler products carry the resulting read-only resource. The edition digest in each release must match. [The independent authority](../../compiler/release/edition.cpp) checks retained standard definition groups in order and verifies their imports. A `$std/` prefix alone confers no authority. An ordinary equation cannot be replaced with a native-looking field read, even if a member with that public name exists.

Native operation names come from the trusted catalog. The caller cannot supply a DLL name, helper address, raw linker switch or native callback in an opcode. Explicit application resources remain application data. Review [external requirements](launcher.md#remove-destination-prerequisites) and third-party redistribution terms when packaging dependencies. Changing the standard edition requires a new release. An implementation-only runtime update with an unchanged provider contract and edition can be supplied by rebundling and recompiling locally.

### Private source and public behavior

- Numbered private names replace ordinary application locals. Standalone source paths become logical module IDs. The public file omits source text, comments, test cases, line tables, development settings and debug checkpoints.
- Preserve public exports, module identities, import spellings, axis labels, fields, named seals, standard definition names and anything used as program data. Literal strings and resources can contain private information supplied by the author. A closed source distribution offers no protection against reconstruction of the algorithm.
- Runtime diagnostics identify locations as `site-N`. The optional JSON site map contains the release identity and private source positions. Check the release identity before translating a reported site. Keep source stepping and live variable inspection in a matching development build.

## Admission and local activation

The [signature adapter](../../compiler/artifact/trust.cpp) accepts a single detached SHA-256 signer and checks the Windows code-signing chain offline. Production verification uses the local Windows trust engine. An explicitly unsigned development release is a separate policy. A failed signature never falls back to development admission.

The verifier checks bounds and signatures before decoding terms. It authenticates standard origins, rebuilds lexical and semantic links and verifies the entry contract. Local compilation accepts only declared role names, requires the entire mandatory set and checks shared-storage constraints for transactional queues. A local operator supplies all bindings. See [the installation transaction](launcher.md#launcher-commands) for activation and rollback.

[Graph tests](../../compiler/tests/hir.cpp) cover malformed records, private projection and exact object round trips. [Application tests](../../compiler/tests/app/release_test.go) cover portable files, admission, hidden paths and runtime faults. [Edition tests](../../compiler/tests/app/release_edition_test.go) put every public member in a real equation, then reopen each batch with only the compiler executable and the HIR. No test executes those synthetic calls.
