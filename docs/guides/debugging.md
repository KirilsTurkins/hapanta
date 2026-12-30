# Diagnose a program one failure at a time

[Guides](README.md) · [Faults, alternatives and tests](../specification/26-error-handling.md)

A warehouse scanner sends stock counts and deliveries as signed bytes. Two bins contain 10 and 70 items. They receive 5 and 60 more. The expected result is 15 in the first bin and 130 in the second, with the original bin order preserved. Three different mistakes can stop this calculation.

Use a [working compiler](tour.md#prepare-a-directory) and a fresh directory. Replace the whole contents of `delivery.hap` at each step. The first comment in a failing example is the part of the diagnostic to look for. Paths and column numbers depend on where you save the file.

## Start with the source

```hapanta reject
⍝ frames do not agree [bin:2] and [batch:2]
stock ← (10‿70)@[bin]
incoming ← (5‿60)@[batch]
⎕ std.io.console.Print stock + incoming
```

```powershell
hapanta check delivery.hap
```

The compiler points to `+`. Both vectors have length two. Look at the names inside the brackets. A batch number cannot tell the program which bin to update. The scanner contract in this example guarantees one count per bin, in bin order, so correct the label at the source. When deliveries really do arrive by batch, first group them by bin ID and align the totals with stock. Simply removing labels would hide an ordering error.

The next version also restores the actual byte representation used by the scanner.

## Find the failing calculation

```hapanta fault
⍝ fixed integer overflow at index 1
stock ← (10i8‿70i8)@[bin]
incoming ← (5i8‿60i8)@[bin]
⎕ std.io.console.Print stock + incoming
```

```powershell
hapanta check delivery.hap
hapanta run delivery.hap
```

The check succeeds. Running the program reaches the second addition. `index 1` is the logical position in the result. It is independent of the line and column pointing to `+`. Adding 70 and 60 would produce 130. The largest signed byte is 127.

Use `⊥` to widen both inputs to exact integers before adding. Widening the result with `⊥ stock + incoming` would happen too late because the phrase reads from the right. Try the corrected calculation.

```hapanta run
⍝ [bin:2] [15 130]
stock ← (10i8‿70i8)@[bin]
incoming ← (5i8‿60i8)@[bin]
⎕ std.io.console.Print (⊥ stock) + ⊥ incoming
```

Run `hapanta run delivery.hap` again. The first pair of brackets describes the axis. The second contains the observed values. If an external format also requires a signed byte, use a [checked conversion](../specification/08-numbers.md#lossless-representation) at that boundary and handle the mismatch.

## Check the expectation

Replace the script with a test and run `hapanta test delivery.hap`.

```hapanta test-fault
⍝ failed assertion
stock ← (10i8‿70i8)@[bin]
incoming ← (5i8‿60i8)@[bin]

"Two bins receive a delivery" ⊨
    total ← (⊥ stock) + ⊥ incoming
    total ≡ 15‿130
```

The calculation succeeded. The displayed assertion compares a named vector with a positional vector. Whole-value match `≡` includes [axis names and element kinds](../specification/09-comparison.md#whole-value-match). Make the intended result part of the test. An assertion about the form helps isolate a future change in the interface.

```hapanta
stock NewStock incoming ← (⊥ stock) + ⊥ incoming

"Deliveries can exceed the scanner width" ⊨
    before ← (10i8‿70i8)@[bin]
    delta ← (5i8‿60i8)@[bin]
    after ← before NewStock delta
    (∷after) ≡ ℤ[bin:2]
    after ≡ (15‿130)@[bin]
    before ≡ (10i8‿70i8)@[bin]

"An empty inventory keeps its axis" ⊨
    none ← (0 ↑ [0i8])@[bin]
    (∷ none NewStock none) ≡ ℤ[bin:0]
```

```powershell
hapanta test delivery.hap
hapanta test delivery.hap --no-opt
```

Both runs should report `2 passed`. Each test states an independent expectation. Comparing two compiler modes alone could miss the same wrong answer in both.

## When the problem is elsewhere

| Symptom | First observation | Next step |
| --- | --- | --- |
| An imported verb is unavailable | Check that the local file works in its own package. | Follow [package resolution](packages.md) from the caller to the alias, package name, locked release if external, exposed module and sharing arrow. |
| A positive input works, an empty one fails | Ask for the output form on empty and unknown axes separately. | Check the [four outcomes for a variable cell length](../specification/14-cells.md#four-outcomes-for-a-variable-cell-length). |
| The program returns a tag before a write | Check the first `↞` whose expected tag differs from the reply. | Trace the [request boundary](providers.md) with a provider that records calls. |
| A script works but the application lacks a handle | Compare the fields of the launch record, development profile and supplied grants. | Read the [launch rules](../library/guides/application/host.md) before changing any access. |
| Only the optimized build fails | Keep the smallest reproducing input, source and `hapanta --version`. | Compare [`hapanta explain` reports](../implementation/optimizations.md#inspect-a-real-decision) with identical options except `--no-opt`. Add `--tests` when the failure is in a test. |

For a longer investigation, use the [debug adapter](../../tools/dap/README.md) to inspect values at a source location. Keep a small test that fails for the same reason before the fix and passes afterwards.
