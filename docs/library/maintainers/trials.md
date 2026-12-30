# Pressure tests from real applications

[Library](../README.md) · [Maintenance](README.md) · [Edition compatibility](evolution.md) · [Dependency checks](checks.md)

Use whole workflows to challenge the boundaries. A composable design must work when a formerly private operation becomes a dependency, when a provider disappears and when an empty array crosses an application boundary. Each exercise distinguishes a current observation from an acceptance test for later work.

## Dispatch with an absent plan

A key-value store knows whether a key is present. The Dispatch service knows which plan was requested and what a client should receive. The [store adapter](../../../compiler/tests/regression/workspace/dispatch/storage.hap) translates each reply exactly once, between `std.storage.kv.Get` and the application’s [read contract](../../../compiler/tests/regression/workspace/dispatch/ports.hap).

| Storage reply for key `id` | Result of `id Translate reply` | Reason |
| --- | --- | --- |
| `⟨absent: ⟨⟩⟩` | `⟨missing: id⟩` | The handler can name the missing plan. |
| `⟨present: p⟩` with `p.id ≠ id` | `⟨invalidPlan: ⟨⟩⟩` | A mismatched snapshot cannot be edited under this key. |
| `⟨present: p⟩` with `p.id ≡ id` | `⟨found: p⟩` | Only a matching snapshot can proceed to validation. |

Run `hapanta test compiler/tests/regression/workspace/dispatch/tests.hap --verbose` from the repository root. The [last two cases](../../../compiler/tests/regression/workspace/dispatch/tests.hap) exercise the missing key through both the port and the [HTTP handler](../../../compiler/tests/regression/workspace/dispatch/http.hap), then exercise a corrupt key directly. For a regression exercise in a disposable copy, replace `id Translate reply` in `Load` with `reply`. The missing-key assertion should fail. Restore the translation before continuing.

The suite checks the in-process status and reply body. The next table also describes expectations for instrumented and remote providers, including read counts and lost acknowledgements.

### Service acceptance trace

| Event | Reads | Commit attempts | Response and next step |
| --- | ---: | ---: | --- |
| Malformed request | 0 | 0 | 400. No grant check needs decoded business data. |
| Well-formed, missing right | 0 | 0 | 403. No storage query reveals plan existence. |
| Authorized, key absent | 1 | 0 | 404 with the requested ID after adapter translation |
| Snapshot contains another ID | 1 | 0 | 500. Do not treat corruption as a miss. |
| Valid snapshot, invalid edit | 1 | 0 | 422 for a business rejection such as excess capacity |
| Base version already stale | 1 | 0 | 409. Refresh before editing. |
| New concurrent writer after read | 1 | 1 | Conditional replacement loses, 409. No automatic replay. |
| Accepted edit | 1 | 1 | 200 with saved snapshot. A repeated edit with the old base is stale. |
| Durable provider loses acknowledgement | 1 | 1 | A future richer adapter preserves the uncertain outcome and reconciles by operation identity. |

The last row requires a richer application port. The `unavailable` tag cannot prove whether a remote write happened. Adding `indeterminate` to the current closed reply would break existing exhaustive cases. Publish a new port and handler or document an explicit conservative translation at a versioned boundary.

## A report without a database dependency

The [invoice example](../../guides/examples.md#tables) owns the source and expected output. Run it against a directory in reverse order, an empty sales vector and duplicate IDs. Check that the duplicate is reported before a missing customer. A service can log one rejection after the calculation. The equation requires no logger, database session, mutable index or global sort configuration.

A future online job with unbounded customers cannot promise constant memory by using `GroupBy`. Partition or spill in an explicitly bounded adapter with a defined merge order. Use the same portable pure equation per partition only where that preserves first-seen group order, adjustments and overflow behavior.

## A file total with no hidden effects

The [file total](../../guides/examples.md#files) is compiled directly from its guide by the [guide tests](../../../compiler/tests/app/guides_test.go). Use the same reducer in a recording provider to distinguish lifecycle failures from bad input.

| Input script | Expected trace |
| --- | --- |
| Empty file | Open, see end, close, write UTF-8 zero and LF once |
| Lines 12, -4 and 7 | One open, three steps, end, close, write 15 and LF once |
| Blank second line | Return `badLine` with 2, close once, no write |
| Second line invalid and later bytes ill-formed | Line 2 still wins. No forced decode of a later line. |
| Read failure after step two | Close and return the read failure. No partial sum on output. |
| Close fails after successful fold | Return cleanup failure retaining the completed reply. No output. |
| Output becomes uncertain after one byte | Preserve confirmed prefix. Never repeat the entire line automatically. |

Test the reducer first with `std.dev.test.WithSource`. Test decoding separately at every byte split, then run the composed file scope with a provider that records close order. The callback never retains a borrowed line cursor. A new input format only needs another source adapter.

## A desktop editor, a batch job and an embedded kernel

These three cases deliberately share no common application framework.

| Case | Stable seam | What changes independently | Qualification |
| --- | --- | --- | --- |
| [Dispatch editor](../../../compiler/tests/regression/workspace/dispatch/screen.hap) | `Start`, model, event and `Step`, request-based send port | Native window, web renderer, headless harness, service client | Existing tests already exercise state and saving. Require a real event loop, focus, accessibility, close-during-save and lost-reply tests before qualifying a renderer. |
| [Concurrent sensors](../../guides/examples.md#concurrency) | Named read requests, synchronized sample forms, one append | Real devices, recorded inputs, a deadline or a different sink | Reverse arrival order, fail either reader, mismatch origin or interval and cancel one child. No append except a complete synchronized pair. |
| [Embedded geometry](../../../compiler/tests/machine/embedding) | Typed pure array entry point and explicit host buffer lifetime | Local CPU feature set, vector width, host application, OS object writer | Compare against the scalar definition at zero and tail sizes. Verify receipts and ownership. No file, console, UI, task or database dependency is needed. |

### A package outside the edition

The [capacity package](../../../compiler/tests/regression/workspace/capacity/package.hap) publishes `period`. The [consumer](../../../compiler/tests/regression/workspace/dispatch/package.hap) names it `cap`. Its algorithm can stay in a private organization registry even if the application is built entirely in Hapanta.

A separate hospital scheduling package could use the same `day` reduction law, validate its own admission policy and supply another `read` and `commit` record. It should not have to publish a new library module, alter a compiler switch, edit the capacity package or globally register a method. Two private implementations of a port can be passed side by side. The same application lock still chooses one release per physical package name.

## Change drills

These are design review exercises. A check mark from the structural linter cannot replace running them against a future implementation.

| Proposed change | Required stable result | Reject if |
| --- | --- | --- |
| Add one text operation in source | Every current entry including `std.text.Show` still resolves through its locked identity | A neighboring file hides an intrinsic or gains one by name |
| Split the HTTP implementation | `std.http.Json` still returns the exact two-field record | A listener, driver, token or global logger becomes necessary |
| Repack maps by column or change a private hash | Lookups, enumeration, groups, ties, NaN and signed zero behavior remain identical | Bucket order leaks into a result |
| Move a deployment from a small CPU to a wider one | Recompile on that host. Preserve exact answers, first faults and capability requirements | An old machine's executable or a new reassociation is silently reused |
| Upgrade Unicode or zone data | Existing locks reproduce prior behavior. A requested update explains changed observations. | Segmentation, casing or instant resolution changes under an unchanged lock |
| Move from memory to a durable store | Introduce an explicit adapter and classify lost acknowledgements | A timeout becomes a miss, false comparison or unconditional replay |
| Replace the client toolkit | The service contract and model are unchanged. Every control keeps its event meaning. | Rendering performs I/O or loses keyboard operation |
| Add a second database driver | Both providers pass the same contract tests and can be selected explicitly | The driver registers a global implementation or introduces a dependency into tables |
| Add a second file format | Decode to the same validated domain values and alternatives | Decoding opens files implicitly or exposes format-specific records throughout the business code |

A design has succeeded when a new backend, provider or private body requires only local tests and its affected contract suites. If a change alters a public observation, apply the [versioning rules](evolution.md) even when no source file needs to move.
