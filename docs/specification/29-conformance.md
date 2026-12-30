# Conformance and implementation limits

A conformance claim identifies a language revision, a library edition, a target profile, the host interfaces in use and any extensions. The rules in this book describe the Windows x64 profile for the language revision on the title page. A program can rely on a profile only within its specified domain. Examples illustrate that domain and provide repeatable observations.

## Observable agreement

Two implementations of a supported program must agree on each required observation of that program. The following distinctions are especially important when comparing a generic evaluation with a specialized loop.

| Observation | Evidence to compare |
| --- | --- |
| Ordinary values | Actual contents, element kind, rank, labels and extents. Include empty results. |
| Compound values | Field names, tag, payload, boxed shape and any required relationships between identities |
| Numbers | Exact results and prescribed rounding, classification of special values and signed zero where observable |
| Form queries | Required constraints, surviving axes, repeated lengths and the answers admitted by the prediction |
| Rejection and faults | Whether the program is admitted, the reached failing operation, required logical position and preceding observable actions |
| Requests | Which operations are performed, the dependencies between them, the replies and required cleanup |
| Concurrent operations | Permitted publication histories, task results and cancellation outcomes |
| Native calls | Required output regions, exact failure convention and preservation of caller obligations |

Compare identities by their relationships within an execution. A fresh revision in one run has no meaningful numerical correspondence to a fresh revision in another. Independent tasks may have different admissible schedules. A test of concurrent writers should establish that exactly one proposal with the same initial ticket can commit, regardless of which writer that is.

Timing, vector width, register allocation, worker count, temporary storage and diagnostic typography do not by themselves determine agreement. A tolerance is appropriate only where the operation permits one. In particular, a change from strict to pairwise reduction or a change to fused arithmetic needs the permission of the source operation.

## Verification method

1. Record the compiler and target, edition, entry files, workspace revision, dependency lock and explicit grants. Use the same source and input for each comparison. Give separate runs equivalent initial resource state.
2. Check both accepted source and deliberately rejected source. Verify the reason for a rejection. A missing file cannot substitute for a malformed literal.
3. Derive expected answers independently of the optimizer. Include a small worked example, an empty extent, a boundary value and a conflicting case where applicable.
4. Execute the program under each supported comparison mode. Compare each run against the expected observations. Agreement between two runs alone cannot establish that either one is correct.
5. For a request, inspect the trace as well as the reply. For a native kernel use an independent caller that checks the ABI and status. For a change to an installed edition, verify the exported names and the source and provider each resolves to.

For example, the following check uses integer arithmetic to give an independent expectation for an ordered fold. It then verifies the axes of a related result and the first occurrence of a repeated key. Each check detects a different kind of substitution.

```hapanta
"Compare values, metadata and positions" ⊨
    x ← (9‿2‿2)@[event]
    (-/ x) ≡ 5
    (-\ x) ≡ (9‿7‿5)@[event]
    (∷ 0 ↑ x) ≡ ℤ[event:0]
    (x ⍳ 2) ≡ ⟨found: 1⟩
```

Save the listing as `observations.hap`. In a distribution supporting the Windows profile the following invocations check the source, run assertions through two compilation paths and inspect the generated plan. Inspecting a plan does not execute its assertions.

```powershell
hapanta check observations.hap
hapanta test observations.hap
hapanta test observations.hap --no-opt
hapanta explain observations.hap --tests --ir
```

## Windows x64 limits

The reference implementation emits native Windows x64 COFF code for a local execution domain with one processor group and a stable process affinity mask. Host feature selection applies to the actual processor set available to the process. A change of domain may require rebuilding. The [native interface](28-interoperability.md) imposes additional buffer, hardware and status requirements.

| Resource | Bound in this profile |
| --- | --- |
| Open lexical delimiters | 128 simultaneously |
| Expression nesting | Parser depth 192 |
| Indented blocks | Block depth 64 below the root |
| Active module dependency chain | 128 modules including the root |
| Array rank | 128 axes |
| Simultaneous native verb invocations | Runtime depth 192 |
| A dense arithmetic kernel graph | At most 4,096 terms in the graph builder |
| Checked map and recurrence count in the C interface | Less than `2^48` elements |

These bounds apply to different resources. A tail call implemented by iteration need not increase the native call depth. A legal expression need not be eligible for a particular kernel. Dimensions, products, allocation sizes, generated displacements and the available address space impose further limits. Crossing an implementation bound can cause rejection or a resource failure. It does not define a wraparound result.

## Scope of the implementation

- [Argument checking](18-functions.md#when-argument-forms-are-checked) in this profile uses the equation and form information available at the call. A direct reference, including a qualified import or a simple verb alias, can retain the equation. The checker need not follow an arbitrary computation through record fields, callbacks or request replies. A missing fact leaves the corresponding check for execution. A successful build alone does not establish that every call will succeed.
- [Prediction](19-laws.md) uses finite checks and runtime descriptions. Pure scalar equations with a concrete numeric, flag, text or character result law can predict the result before evaluating a guard. A data-dependent guard can still block other queries. An unknown shape can prevent empty-frame assembly.
- [Dotted contraction](22-products.md#numerical-observations-and-restrictions) has a specific supported operand pair. A general syntactic derivation is insufficient evidence of an available native operation.
- [Kernel mode](28-interoperability.md#forming-a-kernel-object) accepts a subset of pure equations. Other ordinary programs can still use the application runtime. Explicit fused exports require the features recorded by their object.
- [Packages](06-modules.md) resolve from local members, locked library sources and the toolchain. Record the host configuration separately.
- Trial library contracts, provider limits and optional environmental checks must be identified separately in a report. A successful compiler test does not qualify a live external provider or a deployment.

A useful report names the tested profile, the exact cases, observed results and known exclusions. The [glyph index](30-glyphs.md) supplies the spelling of operations. The rule chapters define the behavior to test.
