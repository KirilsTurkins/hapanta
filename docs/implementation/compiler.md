# From an equation to a compiled function

[Architecture](README.md) · [Syntax](../specification/03-grammar.md) · [Scheduling](simd.md) · [Native boundary](runtime.md)

The [front end](../../compiler/syntax) parses each source file, then the [resolver](../../compiler/workspace/packages.cpp) follows the package graph. The [semantic passes](../../compiler/semantics) determine which facts can be proved at build time and which checks the generated program still needs. The sections below describe the reasoning behind those passes. An abstract proof strategy can describe more cases than the compiler currently recognizes.

Trace a program from [name resolution](#resolving-a-file) through [form reasoning](#form-reasoning) to [typed transformations](#typed-program-and-transformations). For diagnostics, see [what a reader sees](#preserving-what-a-reader-sees).

## Compiling in stages

[The source pipeline](../../compiler/pipeline/compile.hpp) resolves local packages and builds an owning `hir::Program`. [The release reader](../../compiler/release/file.cpp) constructs the same checked type by admitting a portable graph. Only the publisher projects and encodes private source identities. Local source builds never need to serialize and reopen the graph.

[The shared local pipeline](../../compiler/pipeline/local.hpp) has two stages. `pipeline::prepare` returns verified intermediate code. `pipeline::compile` calls it and passes the result to the x64 object generator. Both require the [local hardware profile](host.md). A tool can use `prepare` to examine checkpoints or optimizer decisions without writing an object.

[Semantic lowering](../../compiler/semantics/passes.cpp) has separate entries for resolution, observation, application compilation and tests. The optional `Options::before` callback receives a read-only view of the verified IR after local lowering. The view is valid only during the call. The [command driver](../../compiler/driver/build.cpp) uses it for `explain --ir-before`. If optimization is enabled, the pipeline runs the [whole-program passes](../../compiler/transform/optimize.cpp) and verifies the result again. Debug builds skip the rewrites and keep executable source locations. Kernel exports follow their own validation path.

For native compilation, `--ir-before` means before whole-program rewriting. The [pipeline](../../compiler/pipeline/local.cpp) has already supplied FMA and AVX2 availability to [semantic lowering](../../compiler/semantics/lower.cpp). The verified functions can therefore differ between machines. The [distribution boundary](distribution.md#where-the-compiler-splits) comes earlier.

The [pipeline test](../../compiler/tests/pipeline.cpp) exercises both stages, debug metadata and the launch restrictions on test programs and kernel exports. For syntax and binding information alone, use the [source analysis API](analysis.md). It requires no machine profile.

## Resolving a file

Retain the spelling and position of tokens for diagnostics. A position in the UTF-8 input can have a different byte offset, [source column](../specification/02-lexical-structure.md#decoding-and-source-locations) and UTF-16 position. Preserve the origin while transforming a parsed phrase into calls. The [source analysis and debugging interfaces](analysis.md) carry these positions to tools. Binding identities come from lexical resolution. A source alias receives its own identity even if the computation reuses the same value.

The module environment fixes the roots `here`, `std` and dependency aliases. Ordinary initializer visibility follows [source order](../specification/04-names.md#visibility-in-a-block). Recursive equations, private helpers and exported cases retain their owning scope. Importing a definition must never perform a request. Consider a call using [order pricing](../../compiler/tests/regression/workspace/orders/price.hap).

```hapanta
Bill qty Priced cents
```

```text
apply Bill
  right = apply Priced
            left  = qty
            right = cents
```

The frontend distinguishes lexical roles before it looks for an equation. `cap.period.Remaining` ends with a verb. `p.capacity` is a value path. `+.×` is a derived verb with two operands. `F (x) + y` groups only `x`. `(F x) + y` completes the call before addition. A fork, a short brace and an explicitly named function ultimately use the same representation for a call and its captures.

The [standard workspace](../../library/packages/workspace.hap) uses the application manifest syntax. The [library resolver](../../compiler/workspace/library.cpp) checks member locations, identities, dependency edges and cycles before selecting code. The [module resolver](../../compiler/workspace/packages.cpp) follows `here` within a package and a declared `needs` alias across packages. It checks `exposes` for imports and permits native declarations only in modules registered to their installed owner. For example, [HTTP](../../library/packages/web/http/core/package.hap) exposes [visitors](../../library/packages/web/http/core/visitors.hap) to the server fixture, which uses `web.visitors`. The public registry keeps the module out of `std`. Application dependencies resolve in their own workspace and cannot substitute for an installed dependency.

The [workspace reader](../../compiler/workspace/discover.cpp) maps local names and exact release declarations. [Workspace builds and library releases](workspaces.md) describes the archive layout, lock and cache. The [dependency resolver](../../compiler/workspace/dependencies.cpp) checks the lock and cached source archive. Only `hapanta fetch` supplies the [GitHub transport](../../compiler/fetch/github.cpp). A normal check, build, pack or inspection can run entirely offline. [Library publication](../../compiler/pipeline/library.cpp) checks each exposed module using import semantics and records the source files and imports needed to compile it. One publication shares a verified dependency graph and source snapshot across all exposed modules. Each root selects its own declarations. The [workspace driver](../../compiler/driver/workspace.cpp) plans local check, test and build targets through the ordinary directory command path. A release acquisition validates the graph before materializing any files. Concurrent writers serialize lock publication, recheck the selected releases and old lock, then publish by rename. The [library guide](../guides/packages.md#dependency-and-release-rules) covers the public commands.

Resolve every definition to a stable identity within its package release, module, declaration and valence. Preserve separate bindings for a structural form, the data it describes and a verb taking that form. `line ⇐ ℤ Priced ℤ` produces a description. No ordinary purchase record is allocated.

## One checked equation

Store the following facts per resolved equation. They are internal compiler data, never extra annotations the author must maintain.

| Fact | Example for `Project` | Consumer |
| --- | --- | --- |
| Identity and patterns | Public dyad with two numeric matrix cells | Selection, interface, debugger |
| Cell extraction | Left `row,k` and right `k,col` | Frame agreement and index maps |
| Obligation | Both `k` extents bind the same `n` | Proof, entry check or diagnostic |
| Result description | `f32[row:m,col:p]` plus the agreed frame | Queries, ABI, empty results |
| Body | A contraction containing multiplication and a left fold | Scalar lowering and optimization |
| Observable behavior | Pure, rounded operations, possible shape fault before work | Reordering and fusion |
| Dependencies | Output coordinates independent, `k` ordered per output | Scheduling |
| Source origins | Heading, both cell patterns, `+.×` and call site | Fault reporting, explanations and profiling |

These records can represent a UI handler too. Its body might contain tagged branches, captured callbacks and an ordered chain of performed requests. It has no rectangular work merely by being a verb.

## Form reasoning

Represent forms as a finite graph with scalar kinds, exact record fields, closed alternatives, boxes, callable contracts and arrays. A shape is an ordered list of positional or named axes. Axis identity, length and any data keys live in separate places. A field projection on a vector of records can therefore be a column without equating a customer's identity with its index.

Use three levels of extent knowledge.

1. **Constant.** An input has exactly 19 columns.
2. **Symbolic.** Two dimensions must share the same value of `n`, with a value available at entry. Expressions such as `max(0, length + 1 − width)` can be retained when they are known from shape information.
3. **Data dependent.** A compacted vector has a fresh length between zero and the input count. Its length becomes available after counting or materializing the result. Unrelated unknown lengths never become equal just because their bounds match.

Two operations may share a data-dependent size when their definitions prove the same origin. Give such a size an identity derived from the immutable input, the operation and its equivalence or selection rules. For example, [grouped totals and unique keys](simd.md#one-grouping-calculation-for-four-results) share a count even though neither can predict it from the input length. A filtered vector may share its count with the true indices of its own mask. A second mask of the same shape has no such relationship.

Start with equality classes, nonnegative bounds, constants, simple affine relations and explicit residual checks. Keep size arithmetic mathematical until a checked conversion to machine storage sizes. Avoid treating the general evaluation of a user's function as a decision procedure.

### Solving a call

1. Determine the local verb, valence and permissible cases. Verify that every case consumes the same set of cell axes per argument. Check disjointness and coverage of the admitted inputs. A residual case must be last.
2. Locate the required axes and record the permutation needed to see the cell in declaration order. The unconsumed axes in original order form its frame. An unannotated argument supplies the whole value. Request arguments never lift implicitly.
3. Agree the frames using the [source rules](../specification/14-cells.md). For each input axis, record whether its coordinate comes from a frame coordinate or from a cell coordinate. An absent shared axis needs no load offset. A length-one axis still imposes its own constraint.
4. Instantiate fresh extent variables per use. Unify repeated names across both inputs and the result. A contradiction at build time fails at the relevant call. A condition on a dynamic argument emits a guard before accessing data or allocating a result.
5. Choose a direct body if a single case is known. Otherwise retain a finite tag or value decision over compiled cases. No order-dependent method search is permitted. Joining possible answers produces compatible shapes or closed alternatives.
6. Assemble the agreed frame followed by the result cell axes. Duplicate labels or nonuniform unboxed result cells fail. A zero-volume frame needs a recoverable result cell shape. Never sample a fictitious first element.

For `Project` with left `f32[batch:64,row:2,k:3]` and right `f32[k:3,col:19]`, the left cell removes `row,k`. The left frame is `batch:64`. The right frame is empty. The solver produces `m=2`, `n=3`, `p=19` and `f32[batch:64,row:2,col:19]`. It also produces these coordinate relationships.

```text
output[batch, row, col] reads
  left [batch, row, k]
  right[       k, col]
  k in increasing order for each (batch, row, col)
```

There is no physical copy of the right argument implied by its reuse. With a matching right batch axis the second map includes `batch`. A shared symbolic size with unknown equality generates one entry check. A right `k:4` fails even when the batch has length zero.

## Form queries without an evaluator

A form query uses the shape and result relationships of a checked body. The compiler constructs those relationships from typed operations and checked contracts. It does not execute arbitrary Hapanta code during a build. A constant query can disappear into a form constant. A query involving runtime dimensions becomes ordinary compiled arithmetic, guards and descriptor construction. A conditional with unknown data joins its reachable alternatives.

```hapanta
(∷Bill cart) ≡ Bill ∷cart
```

The left side asks about the answer to an actual call. The right side asks about what can be predicted from the input's form. Eliminating the actual call is legal only if its effects, faults and possible nontermination are preserved. For a filter, the left side might know an exact count that the right side cannot predict. For a checked addition the distinction is observable.

```hapanta
Bump x∷i8 ← x + 1i8
Bump i8                         ⍝ i8
∷Bump 127i8                     ⍝ overflow before a form is returned
```

| Situation | What a query can promise | What a value call must do |
| --- | --- | --- |
| `Bill line[order:0,item:3]` | `ℤ[order:0]` | Return a typed empty vector with no cell calls |
| `Bill line[order:2,item:0]` | `ℤ[order:2]` | Produce the two additive identities |
| `Positive ℤ[day:4]` for a positive filter | `ℤ[day]` with a length bound | Preserve selected values in order and determine the count |
| `Three text[2]` for width-three windows | `text[0,3]` | Preserve the width without indexing a missing sample |
| Unknown callback without a result contract | Only facts implied by its visible interface | Use a compiled compatible entry, or reject a call that requires more information |

A query never contacts storage. A request builder describes an operation with a reply form. It can be inspected through its declared contract. Attempting to perform a description in a pure equation is a static error.

### Laws and recursion

A law such as `Bill line[item] ⊨ ℤ` is checked against every successful return, including all early alternatives. The left side is a domain of calls. On that domain, a more precise inferred answer may satisfy the promised form. Record fields, numeric kinds, axes and repeated extents participate in the check. A law can never grant permission to ignore an error.

A recursive call can rely on a declared contract for a successful return. That does not prove termination. The [result-law checks](../../compiler/semantics/laws.cpp) reject known contradictions. An unresolved promise can require a check at a return boundary. For pure scalar equations a concrete numeric, flag, text or character law supplies the result of a form query or an empty lift after dispatch and frame agreement. The [recursive example](../specification/19-laws.md#attaching-a-result-law) and [Go checks](../../compiler/tests/app/scalar_laws_test.go) cover guarded calls and mismatched frames.

A solver generalizing this analysis to mutually recursive groups would have to bound inference, including cycles that add an array dimension at each step. An unresolved assertion cannot become an unchecked optimizer assumption. A quoted test heading with `⊨` instead introduces executable test code.

## Typed program and transformations

After fusion, the [reachability pass](../../compiler/transform/prune.cpp) removes unused private descriptors and capture loads. It follows native addresses from the application entry point and preserves callbacks passed in records, returned by other algorithms or used by the test harness. A discarded result alone never justifies deleting a request or a calculation that might fail. [Closure tests](../../compiler/tests/regression/closures.hap) exercise these cases.

Keep ordinary native control flow and structured array operations in the same typed program. Each computed value has one definition. Branches pass values to successor blocks. The body of a higher-order array operation is another typed region with arguments and a yield. A region can refer to an outer immutable capture. It cannot hide a request.

| Operation family | Information that survives optimization |
| --- | --- |
| Constants, records, alternatives, closures and calls | Exact form, field or tag, target set, captures, return sites |
| Guard, branch, continuation and return | Control dependence, reachable alternatives, source coordinates |
| Build a request, perform, release | Capabilities, lifetime, control path and order token |
| Map, zip and outer product | Domain, operand coordinate maps, independent axes |
| Fold, tree fold, scan and contraction | Operand, ordered axes, seed or empty rule, reduction tree |
| Slice, permutation and structural update | Mapping into owner, shape, uniqueness requirements |
| Gather, compact, grade and scatter | Index validity, order, result count and destination conflicts |
| Arithmetic, conversion and checked access | Exact or finite semantics, error origin, possible exceptions |

A control-flow edge carries the current effect token where necessary. A performed request consumes one token and produces a successor on its path. Joining branches joins alternatives, without performing work from an untaken branch. The token is an ordering constraint in the compiler. The final executable needs no token object. Faulting pure code separately retains its semantic order, including its position relative to performed requests.

Here is a **schematic compiler dump** for the public projection. This notation is private to the design discussion. Hapanta source still has one spelling.

```text
function Project(a, b)
  require extent(a, k) = extent(b, k)          origin = shared n
  domain = agree(frame(a), frame(b))
  result = domain ++ [row:m, col:p]
  contract result over k:n
    index a = [batch, row, k]
    index b = [k, col]
    pair    = multiply f32, round separately
    combine = add f32, order = left, seed = first, empty = +0
  return result
```

In the dump the index maps illustrate a call where only `a` is batched. The scheduler may tile output coordinates or put columns into lanes. It cannot change the contracted axis order merely because an alternative tree is cheap.

### Specialization and code size

A useful specialization key includes the resolved equation, concrete scalar or record forms, cell and frame ranks, axis maps, known higher-order callees and required arithmetic or effect semantics. Each local native specialization also records its layout class, required features, ABI and selected [machine plan](host.md#reuse-and-invalidation). Dynamic extents are ordinary parameters by default. Compile a fixed-size variant only for a demonstrated shape-sensitive opportunity, such as a channel count of three.

1. Compile a generic native entry for the admitted dynamic shapes or finite tag set. Its loops can read rank, extents and strides from descriptors.
2. Specialize a known callback or case when it removes meaningful per-element work. A closure with a known body and varying capture data can pass those captures as extra parameters.
3. Cache locally by canonical structure, including the compiler, target, source dependencies and installation identity. A new customer ID, array length, ordinary capture value or pointer address cannot grow the code cache by itself.
4. Bound cloning by code size and nesting depth. If a legal compiled generic entry exists, prefer it when the budget is spent. When recursion demands an unbounded family of incompatible representations, require a stable representation such as a box or a common contract. Report the expansion path at build time.
5. Produce explanation data recording which call was selected, which checks remain, which values escape and why a profitable-looking rewrite was declined.

For [`InvoiceFor`](../../compiler/tests/regression/workspace/shop/invoice.hap), `Retail` captures the known `Cost` verb. `Net` captures a different pure equation. Both may specialize with the shared invoice logic and retain their different policies. Passing an unknown compatible policy at run time leads to a native indirect call. Its declared behavior restricts transformations. The policy cannot supply source text for evaluation.

## Preserving what a reader sees

Define an unoptimized native build with the same checks and numerical choices as the optimized build. It is the differential reference. Compilation must preserve successful values, reachable alternatives, the sequence of external actions and the first observable fault, including its logical coordinate and definition.

A useful hard case is a failing producer followed by a failing consumer. Suppose the earlier array expression fails at position 17 and a subsequent calculation would fail at position 1. Naive fusion could report 1 before discovering 17. A valid plan proves one operation safe, preserves the earlier stage, or records candidate failures in private state and chooses the earliest **semantic** failure. An effect cannot execute on the assumption that no earlier failure exists.

### Fault order follows the cell boundary

Compare [the whole-vector body](../../compiler/tests/regression/vector.hap) with [the scalar body](../../compiler/tests/regression/step.hap). Both increment twice. The [successful examples](../../compiler/tests/regression/numerics.hap) call these strategies `StepVector` and `StepOne`.

Give each definition `2147483646i32‿2147483647i32`. Index 0 would overflow in its second addition. Index 1 would overflow in its first.

| Definition | Order of visible events | Required report |
| --- | --- | --- |
| `StepVector` | One vector call. Finish statement 1 across the vector before statement 2. | First addition, index 1 |
| `StepOne` | Two scalar calls. Finish both statements at index 0 before visiting index 1. | Second addition, index 0 |

For successful inputs both return the same values. A compiler that inlines both as two flat maps and discards the original nesting can lose the required diagnostic. Keep a path of enclosing frame coordinates, statement positions and operation sites in their original nesting order. Compare those paths lexicographically when several pure operations could fault. For the two cases the keys simplify to `(statement, index)` and `(index, statement)` respectively. The scope of an effect or a possibly divergent call further restricts speculation.

The [frame fault test](../../compiler/tests/app/faults_test.go) checks both failures and their source lines with the default, unoptimized, SSE2 and scalar settings. A fused implementation can keep separate failure masks and select the first fault in logical order. This works here because checked addition can be computed without trapping or invoking undefined behavior and all candidate results are private.

A branch guarding a division must suppress the invalid operation for inactive lanes. A loop with an unknown termination property cannot be deleted because its result is unused. Recording purity alone is insufficient to establish either transformation.

[The schedule rules](simd.md) give concrete numerical and memory examples. The [custom object backend](backend.md) takes a scheduled plan to encoded bytes, symbols and relocations. Run [`compiler.pipeline`](testing.md) to check the verified stages and object emission.

In a source build, [preparation](../../compiler/pipeline/compile.cpp) releases the source graph before native emission. After producing diagnostics and any requested reports, the [driver](../../compiler/driver/build.cpp) discards the lowered program and resource bytes. It retains the source checkpoints needed to publish debug metadata. For a packaged build, the driver releases the verified HIR graph after its last use in compilation or support selection. A `run` command can then release its object and image buffers before waiting for the application to exit.
