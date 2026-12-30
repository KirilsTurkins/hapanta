# Developer tools

[Library](../../README.md) · [Guides](../README.md) · [std.dev](../../modules.md#dev) · [Testing](testing.md) · [Development packages](../../packages.md#development)

Use coverage probes to see which outcomes a test reaches and guide the next inputs a fuzzer tries.

## Exercise a target

These examples need no grants. Give a probe a stable ID for each outcome you want to measure. A fuzzer can use the same IDs to decide which inputs to keep. This target rejects a mutated number and reports the exact input.

```hapanta
i Generate stream ← i + 10 ∣ (stream std.math.random.Take 1).values[0]
value Mutate stream ← value + 100
Observe value ← ⟨ok: value < 100, hits: ["entry"]⟩

"Replay the first failing input" ⊨
    options ← ⟨seed: 1, count: 4, generate: Generate, mutate: Mutate, target: Observe⟩
    ⟨failed: fault⟩ ↞ std.dev.fuzz.Run options
    fault.index = 1
    fault.input = 101
    ¬ (Observe fault.input).ok
```

Record inputs to a state transition when a single example depends on earlier actions. Include any clock readings or provider replies that affected each decision. During replay the transition runs with those recorded values.

```hapanta
a Add b ← a + b
"Check each state" ⊨
    add ← Add
    tape ← add std.dev.replay.Record ⟨initial: 2, inputs: 3‿4‿5⟩
    (add std.dev.replay.Run tape) ≡ ⟨replayed: 14⟩
```

For elapsed durations use `std.dev.bench.Sample` with a timer. For CPU and process memory changes use `⎕ env.system std.dev.profile.Measure ⟨count: 3, work: Work⟩` with the system grant. The latter includes other threads and the cost of observation. To find the outstanding allocations in a specific workload, pass its allocation and release events to `std.dev.memory.Analyze`. Inspect `report.live` for the allocating site, size and original event index.

## Editor protocols and source trees

Each command can build in its own workspace using the same installed library. The editor servers supply their own message handlers and state. The language server receives input through `std.dev.analysis.Receive` and the debugger through `std.dev.debug.Receive`.

| Module | Use |
| --- | --- |
| `std.dev.frames` | Supply a port, receive function, handler and initial state to `Run`. The decoder retains partial input and extracts pipelined messages. `Send` encodes a JSON value, and `SendBytes` frames an encoded payload. |
| `std.dev.message` | Decode an open JSON object, look up literal keys with `Field` and read optional typed fields. Elements of heterogeneous arrays stay boxed. |
| `std.dev.coordinates` | Convert Windows file URIs and paths, translate UTF-16 ranges to scalar offsets and apply document edits. |
| `std.dev.sources` | Visit Hapanta sources one file at a time with `Walk`. The caller supplies file access, a diagnostic sink, exclusions and a processing callback. |
| `std.dev.peer` | Exercise a framed editor process using `std.dev.test.WithSession`. The test runner handles partial frames, timing, bounded failure transcripts and cleanup. |

For example, the rocket in `a🚀b` occupies four UTF-8 bytes, two UTF-16 code units and one Unicode scalar. A `Content-Length` frame counts all four bytes. The UTF-16 offset of `b` is 3 and its zero-based scalar offset is 2. A byte order mark can also change the first column of an open buffer.

[Language server](../../../../tools/lsp/README.md) · [Debug adapter](../../../../tools/dap/README.md) · [Source walker](../../../../library/packages/development/protocols/devsources.hap) <!-- checkout -->
