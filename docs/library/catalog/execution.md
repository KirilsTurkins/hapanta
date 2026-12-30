# Requests, files, streams and concurrency

[Library](../README.md) · [Catalog](README.md) · [Index of names](../modules.md#io) · [Lifetime and failure rules](../maintainers/contracts.md#scope-exit) · [File example](../../guides/examples.md#files) · [System operations](../guides/system/operations.md) · [Archive limits](../guides/system/operations.md#stdioarchive)

One `⎕` performs one request description. An array expression never starts work on a socket, file or UI. Explicit coordinators can perform child descriptions within their scope. Numerical worker scheduling remains a private compiler/runtime choice.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| io.console.terminal | system/terminal | C | - | terminal | Dimensions ReadRaw |
| io.console.controls | system/terminal | B | text.show text.units | pure | Color Cursor |
| os.process.snapshot | system/process | C | - | system | List Usage |
| os.resource.counters | system/host/information | C | - | system | Sample Limits |
| os.resource.averages | system/host/information | B | - | pure | Utilization Load |
| os.clock | system/host/information | C | time.unix | system | Timing |
| os.mount.drives | system/host/information | C | - | system | List |
| os.directory.paths | system/host/identity | C | - | user | Standard |
| os.device.inventory | system/host/information | C | - | system | List |
| os.service.lifecycle | system/host/signals | C | os.signal.control task.using | lifecycle | Run |
| os.environment.expand | system/process | B | text.units text.search text.join | pure | Expand |
| os.permission.inspect | system/files | C | io.path.relative | files | Descriptor Check |
| os.power.supply | system/host/information | C | - | system | Status |
| os.power.events | system/host/information | B | - | pure | Changes |
| io.fs.durable | system/files | C | io.path.relative task.using | files | WithCreate Sync Sparse Zero |
| io.fs.volume | system/files | C | io.path.relative | files | Identity SameFile Canonical Capacity HardLink SymbolicLink ReadLink |
| io.fs.extended | system/files | C | io.path.relative text.units | files | Attribute SetAttribute |
| ipc.pipe.stream | system/ipc | C | task.using | ipc | WithServer WithClient |
| ipc.shared.region | system/ipc | C | task.using | ipc | WithRegion |
| ipc.queue.messages | system/ipc | C | task.using | ipc | WithReceiver Send |
| ipc.semaphore.acquire | system/ipc | C | task.using | ipc | WithPermit |
| ipc.local.framing | system/ipc | B | - | pure | Frame Parse |
| ipc.rpc.request | system/ipc | B | ipc.local.framing | scope | Call Reply |
| ipc.bus.external | system/ipc | B | bytes.base text.units | scope | Authenticate |
| ipc.bus.messages | system/ipc | B | math.number.convert | pure | Method Parse |
| hardware.serial.port | system/hardware/ports | C | task.using | serial | WithPort |
| hardware.can.frames | system/hardware/industrial | B | - | pure | Encode Parse |
| hardware.modbus.wire | system/hardware/industrial | B | bytes.fixed | pure | Tcp ParseTcp Rtu ParseRtu ReadHolding ReadCoils ReadDiscrete ReadInputs WriteCoil WriteRegister WriteCoils WriteRegisters MaskWrite ReadWrite Reply |
| hardware.modbus.query | system/hardware/industrial | B | hardware.modbus.wire | scope | Call |
| hardware.bacnet.wire | system/hardware/bacnet | B | bytes.fixed text.units | pure | Encode Decode Match |
| hardware.bacnet.client | system/hardware/bacnet | D | hardware.bacnet.wire net.udp.socket | network | Call |
| hardware.bacnet.subscription | system/hardware/bacnet | D | hardware.bacnet.wire task.using net.udp.socket net.udp.listener | network | WithSubscription |
| hardware.bacnet.notifications | system/hardware/bacnet | B | hardware.bacnet.wire | scope | Receive |
| hardware.opcua.binary | system/hardware/opcua | B | bytes.fixed text.units | pure | NodeId ParseNodeId Variant ParseVariant Encode Decode |
| hardware.opcua.services | system/hardware/opcua | B | hardware.opcua.binary | pure | Request Reply |
| hardware.opcua.session | system/hardware/opcua | D | hardware.opcua.services task.using net.client io.bytes io.reader | network | Discover WithSession |
| hardware.opcua.channel | system/hardware/opcua | B | hardware.opcua.services | scope | Call |
| hardware.usb.inventory | system/hardware/buses | C | - | system | List |
| hardware.usb.packets | system/hardware/buses | B | - | pure | Setup Descriptor |
| hardware.usb.transfer | system/hardware/buses | B | hardware.usb.packets | scope | Control |
| hardware.hid.reports | system/hardware/buses | B | - | pure | Report Parse |
| hardware.bluetooth.packets | system/hardware/buses | B | - | pure | Command Event Advertising |
| hardware.i2c.transaction | system/hardware/buses | B | - | scope | Transfer |
| hardware.spi.duplex | system/hardware/buses | B | - | scope | Exchange |
| hardware.gpio.lines | system/hardware/buses | B | - | scope | Read Write |
| os.facts | system/host/information | C | - | system | Info |
| os.user.profile | system/host/identity | C | - | user | Current |
| os.signal.control | system/host/signals | C | - | lifecycle | Wait Notify |
| app.process.pipes | system/process | C | task.using | spawn | WithPipes |
| io.fs.modify | system/files | C | io.path.relative | files | CreateDirectory CreateDirectories Remove Move Rename Permissions |
| io.fs.attributes | system/files | C | io.path.relative | files | Watch |
| io.fs.walk | system/files | C | io.fs.tree io.path.names text.units text.glob.operations | files | Walk Glob |
| io.fs.delete | system/files | C | io.fs.walk io.fs.modify | files | RemoveAll |
| io.fs.temporary | system/files | C | io.fs.delete task.using | files | WithTempDirectory |
| io.fs.batch | system/files | C | io.fs.temporary io.fs.tree io.fs.modify io.fs.replace io.path.names text.unicode text.show | files | ReplaceMany |
| io.fs.copy | system/files | C | io.fs.read io.fs.write task.stream.pull | files | CopyFile |
| io.fs.random | system/files | C | io.path.relative task.using | files | WithFile ReadAt WriteAt Append Truncate |
| io.fs.seek | system/files | B | - | scope | Seek |
| io.fs.scratch | system/files | C | io.fs.modify task.using | files | WithTempFile |
| io.fs.region | system/files | C | io.path.relative task.using | files | WithLock WithMapping |
| io.archive.zip | system/archives | B | io.path.relative text.units text.fields text.unicode compress.deflate.codec | pure | Create Create64 Extract |
| io.tar.archive | system/archives | B | io.path.relative text.units text.fields text.unicode text.show | pure | Create Extract |
| io.cpio.archive | system/archives | B | io.path.relative text.units text.fields text.unicode bytes.base | pure | Create CreateCrc Extract |
| io.sevenzip.archive | system/archives | B | io.path.relative text.units text.fields text.unicode text.utf16.codec compress.lzma.codec | pure | Create Extract |
| io.console.input | system/terminal | B | - | stdin | ReadLine |
| io.console.numbers | system/terminal | B | io.console.input math.number.convert math.number.parse | stdin | ReadI32 ReadF32 |
| io.console.output | system/terminal | B | text.show | stdout | Print |
| app.process.args | system/process | B | - | argv | Arguments |
| app.deployment.install | system/process | C | - | deploy | Locations Stage Place Run Publish Discard AddPath Scan |
| app.process.launch | system/process | C | task.using | spawn | Run |
| os.environment.snapshot | system/process | C | - | env | Read |
| dev.analysis.inspect | development/protocols | D | text.join | analysis | Inspect |
| dev.analysis.input | development/protocols | D | - | analysis | Receive |
| dev.debug.session | development/protocols | D | - | debug | Prepare Control Receive |
| task.stream.pull | concurrency/streams | B | - | source | Next |
| task.stream.fold | concurrency/streams | B | task.stream.pull | source | FoldUntil |
| task.stream.views | concurrency/streams | B | - | pure | Unfold Map Take Filter Batch |
| task.stream.compose | concurrency/streams | B | task.stream.views | pure | From Drop Enumerate TakeWhile DropWhile Zip Concat Scan |
| task.stream.collect | concurrency/streams | C | task.stream.fold | source | Collect |
| task.stream.merge | concurrency/streams | C | task.stream.pull task.stream.views task.monitor task.all task.race | source | Merge |
| task.stream.fanout | concurrency/streams | C | task.stream.pull task.channel.queue task.all | source | Broadcast |
| task.stream.timing | concurrency/streams | C | task.stream.pull task.stream.views task.monitor task.race task.limit time.timer | source | Debounce Window |
| task.stream.rate | concurrency/streams | C | task.stream.pull task.stream.views time.timer | source | Throttle |
| task.stream.parallel | concurrency/streams | C | task.stream.pull task.stream.views task.many | source | ParallelMap |
| task.pair | concurrency/tasks | B | - | scope | Both |
| task.using | concurrency/tasks | B | - | scope | Using |
| task.update | concurrency/tasks | B | - | scope | Update |
| task.monitor | concurrency/tasks | B | task.using | scope | WithMonitor |
| task.many | concurrency/tasks | B | - | scope | EachBounded |
| task.all | concurrency/tasks | C | - | scope | All |
| task.limit | concurrency/tasks | C | time.timer | timer | Within |
| task.race | concurrency/tasks | C | - | scope | Race FirstSuccess |
| task.retry | concurrency/tasks | C | time.timer | timer | Retry |
| task.once | concurrency/tasks | B | task.monitor task.using | scope | Once |
| task.channel.queue | concurrency/tasks | B | task.monitor | scope | WithChannel Send Receive Close TrySend TryReceive |
| task.channel.select | concurrency/tasks | C | task.channel.queue task.race | scope | Select |
| io.hash | system/files | C | bytes.hash.operations task.stream.pull | source | Hash |
| io.fs.hash | system/files | C | io.fs.read bytes.hash.operations task.stream.pull io.path.relative | files | Hash |
| io.fs.read | system/files | B | io.path.relative task.using | files | WithRead |
| io.fs.write | system/files | C | io.path.relative task.using | files | WithReplace |
| io.fs.tree | system/files | C | io.path.relative | files | List Metadata |
| io.fs.contents | system/files | C | io.fs.read task.stream.pull text.units | files | ReadBytes ReadText |
| io.fs.replace | system/files | C | io.fs.write text.units | files | ReplaceBytes ReplaceText |
| io.lines | system/files | B | io.fs.read task.stream.pull task.stream.views task.using text.units | files | WithLines |
| io.bytes | system/files | B | - | sink | Write Flush |
| io.text | system/files | B | io.bytes text.units | sink | WriteLine |
| io.copy | system/files | C | task.stream.pull io.bytes | scope | Copy |
| io.read | system/files | C | task.stream.pull text.units | source | ReadAll ReadText |
| io.exact | system/files | D | task.stream.pull task.using | source | WithReader ReadExactly |
| io.delimiter | system/files | D | io.exact task.stream.pull task.using | source | ReadUntil |
| io.reader | system/files | D | io.delimiter io.exact task.stream.pull task.using | source | SkipExactly |

## System and device boundaries

[Industrial protocols](../guides/system/industrial.md) separate Modbus PDUs, BACnet/IP datagrams and OPC UA messages from the connection or serial controller. The Modbus adapter must supply one complete response. A directed BACnet exchange matches the invocation and property. The UA client requires explicit selection of its anonymous, unprotected profile.

[System operations](../guides/system/operations.md) describes the host grants,
file guarantees, callback protocols and wire limits. [Local IPC](../guides/system/operations.md#stdipc)
and [hardware](../guides/system/operations.md#stdhardware) use separate namespaces
because a kernel endpoint and a device controller have different access and
lifetime rules. Pure codecs accept bytes independently of either resource.

## Local tool transport

Call `⎕ env.analysis std.dev.analysis.Inspect ⟨paths: ["main.hap"], documents: []⟩` to inspect one file on disk. List several paths to share a single snapshot. Each overlay has a `path` and unsaved `text`. Include both vectors, using 1 through 512 paths and up to 512 overlays. Each path is nonempty, free of NUL and at most 32,768 UTF-8 bytes. Each overlay body may contain up to 8 MiB. All paths and bodies together may contain up to 32 MiB. Relative paths start in the tool's working directory. The success tag `analysis` contains UTF-8 bytes for a [JSON array of source reports](../../implementation/analysis.md#batch-input) in path order, even for one root. Check the diagnostics inside each report.

With the `debug` grant, call `⎕ env.debug std.dev.debug.Prepare ⟨program: "main.hap"⟩` to build a saved program locally. A package directory works too. Optional `cwd` sets the base for a relative program path. Without it, the child runs in the source or package directory. The `stdin` file is relative to the child's working directory. Supply `args` and `grants` as vectors of text. Both default to empty. Text arguments may be empty, grant names must be nonempty and none of the strings may contain NUL. The `noDebug` flag defaults to `false`. Successful preparation returns `prepared` with a UTF-8 JSON array of executable sites, empty when checkpoints are disabled.

`std.dev.debug.Control` accepts `"start"`, `"advance"`, `"snapshot"` or `"close"`. `std.dev.debug.Receive` delivers input and debuggee events. `std.dev.analysis.Receive` reads only the source client's input. Passing the other module's port returns `failed` before reading from the channel or launching a process.

## Example · Bound parallel work

Set a maximum number of concurrent requests while keeping the result in logical input order.

```hapanta
⎕ Label n ← ⟨key: n, square: n × n⟩

"An ordered collection keeps duplicate inputs" ⊨
    ids ← 4‿1‿3‿1
    spec ← ⟨items: ids, run: Label, limit: 2⟩
    rows ← ⎕ std.task.EachBounded spec
    rows.key ≡ ids
    rows.square ≡ 16‿1‿9‿1
```

The two occurrences of 1 describe two calls. The bound constrains admission, while result positions follow `ids`. A completion trace can have a different order. The [two-sensor example](../../guides/examples.md#concurrency) uses named requests instead.

## Launch and processes

The console entry operations and `std.app.process.Arguments` bind to the running process. The [launcher](../guides/application/host.md#grant-reference) can also supply explicit standard input, output and argument slots. Name resolution never grants them. A library intended for embedding should accept the required reader, sink or argument vector. The host can replace or omit these slots.

| Request | Promise |
| --- | --- |
| `⎕ std.app.process.Arguments ⟨⟩` | Return a snapshot of the application's arguments in order, excluding the executable and driver flags. No shell expansion by the library. |
| `⎕ env.env std.os.environment.Read name` | Read a granted variable as `⟨present: text⟩` or `⟨absent: ⟨⟩⟩`. Pass `⟨⟩` to obtain the whole granted snapshot. |
| `⎕ env.spawn std.app.process.Run spec` | Return `captured` with numeric `status` and byte vectors `stdout` and `stderr` after the granted executable exits. |
| `⎕ std.io.console.Print x` | Diagnostic display and one host line ending. Return unit. A failed write faults. |
| `⎕ std.io.console.ReadLine ⟨⟩` | Read one text line without its terminator. An empty line is empty text. End of input faults. |
| `⎕ std.io.console.ReadI32 ⟨⟩`, `ReadF32` | Read one line and return a positional vector of the indicated width. ASCII whitespace separates tokens. Whitespace-only gives zero items. A malformed token faults. |

The [numeric readers](../../../library/packages/system/terminal/console.hap) declare their reply forms with `⎕ ReadI32 · ⊨ i32[·]` and `⎕ ReadF32 · ⊨ f32[·]`. They consume one line when performed. A leading minus sign is allowed. A leading plus sign is rejected. Decimal exponents may have either sign. Float input also accepts case-insensitive `inf`, `infinity`, `nan`, and `nan(payload)` with an ASCII alphanumeric or underscore payload, including the empty payload. The console keeps the historical spelling of `nan(ind)` for a negative quiet NaN and `nan(snan)` for a signaling NaN. A nonzero value rounding to zero or infinity is a range error. The first bad token is reported. Use `std.math.number.Parse` when the caller needs to handle ordinary decimal input as tagged results.

For recoverable input, use a supplied stream.

[Run](../../../library/packages/system/process/process.hap) starts the exact executable selected by `spawn` in that executable’s directory. Arguments are separate text values, including empty strings. Omit `args` for an empty argument vector. The child starts with an empty environment by default. Supply `stdin` as a byte vector to write before waiting. The parent closes input after the last byte. Supply `environment` as a record or a vector of `⟨name, value⟩` entries. For example, a Windows child using sockets may need `SystemRoot`. Grant just that name to the parent with `--grant env=SystemRoot` and pass its value explicitly.

The optional `limit` defaults to 65,536 bytes per stream and accepts 0 through 1,048,576. The optional `timeoutMs` defaults to 10,000 and accepts 1 through 3,600,000. Invalid budgets return `range`. Oversized input returns `limit` before launch. A nonzero exit still produces a captured report. A launch failure, duplicate environment name, timeout or output overflow returns `⟨childFailed: ⟨⟩⟩`. If the supervisor exits, the operating system terminates the child and its descendants.

## Streams are pulled, arrays are values

A source supplies a request verb `next` with unit input. See the [concrete port forms](../../guides/providers.md#a-pull-protocol) and their substitution tests. Its successful element form is fixed at the boundary. The lifetime belongs to the enclosing scope. The port can be implemented by a file, an in-memory fixture, a database cursor or an application. This makes a source useful before a universal parameterized type exists.

| Phrase | One operation |
| --- | --- |
| `⎕ s std.task.stream.Next ⟨⟩` | Ask the source once for `item` with a value, `end` with unit or `readFailed` with `⟨position,reason⟩`. An end or failure is terminal. Repeated observation cannot advance the provider. |
| `std.task.stream.Unfold ⟨initial,step⟩` | Build one cursor. A pure or request step receives the current state and returns `⟨item: ⟨state, value⟩⟩`, `⟨skip: state⟩`, `⟨end: ⟨⟩⟩` or `⟨readFailed: ⟨reason⟩⟩`. The cursor counts delivered items. It remembers the end or the first failure. |
| `s std.task.stream.Map ⟨apply: Double⟩` | A pure view applying the supplied pure verb to each pulled item. Cardinality and order preserved. |
| `s std.task.stream.Filter ⟨keep: Positive⟩` | A pure view retaining items whose pure predicate returns a scalar flag. May need many input pulls for one result. |
| `s std.task.stream.Take n` | A pure view of at most `n` items. A zero limit reaches end with zero input pulls. No extra pull to check for more. |
| `s std.task.stream.Batch n` | A pure view packing up to `n` scalar items into a positional vector per pull. Positive capacity. A short final batch consumes the end event. The next pull returns end without pulling the source again. No empty batch is emitted. |
| `⎕ s std.task.stream.FoldUntil ⟨initial,step⟩` | Pull, apply the pure step, then decide whether to pull again. See below. |
| `⎕ s std.task.stream.Collect limit` | Positional vector of scalar items under `collected`, `readFailed`, or `limit` with the bound. Read at most one extra item to detect overflow. Use `Take` first to truncate intentionally. |

A source view is a borrowed description. Building it never performs a pull. Multiple views over the same source share its cursor. There is one consumer at a time. Replay requires a new source. An explicitly concurrent fan-out would require a distinct contract, capacity and slow-consumer policy.

The source's `position` is the zero-based number of successfully delivered items at that boundary. `reason` is diagnostic text. A text decoder may additionally report its source byte position in a separately specified diagnostic. A failure during a batch discards the incomplete batch and returns the failure, without pretending EOF. A bounded batch may escape as an owned snapshot. Borrowed buffers have to be consumed within their documented lifetime.

### Building a stream pipeline

Each constructor below is pure. A pull can consume input. The first terminal result stays attached to the outer cursor, with failures numbered by items delivered by that cursor. Keep both inputs of a two-source view inside their original scopes.

| Call | What the next pull does |
| --- | --- |
| `std.task.stream.From xs` | Open an independent cursor over the items of a rank-one array, in encounter order. Two calls on the same vector start at zero. |
| `s std.task.stream.Drop n` | Skip at most `n` items on the first pull, stopping on failure or end. Require a nonnegative exact integer. |
| `std.task.stream.Enumerate s` | Emit `⟨index,item⟩` with a zero-based index. Enumerating after filtering numbers the retained items. |
| `s std.task.stream.TakeWhile ⟨test: P⟩` | Consume the first item for which `P` is false and end there. Subsequent input remains available on `s`. |
| `s std.task.stream.DropWhile ⟨test: P⟩` | Emit the first item for which `P` is false. Forward every later item without calling `P` again. |
| `a std.task.stream.Zip b` | Pull `a` first. If it yields an item, pull `b`. Emit `⟨left,right⟩` per pair. Stop at the first end or failure. A terminal reply from `b` consumes one unmatched item from `a`. |
| `a std.task.stream.Concat b` | Read `a` to its normal end before pulling `b`. A failure from `a` leaves `b` untouched. The caller supplies compatible element forms. |
| `s std.task.stream.Scan ⟨initial,step⟩` | Pass `⟨state,item⟩` to a pure step and emit its returned state. Omit the initial seed. The optional `state` form checks the seed and every update as in `FoldUntil`. |
| `⎕ std.task.stream.Merge ⟨left,right,run⟩` | Give the request builder `run` a cursor over two independently pulled inputs. Preserve order within each source. End when both end. Report a read failure at the merged output position. |
| `⎕ s std.task.stream.Broadcast queues` | Send each item to every channel of a nonempty vector, waiting for all sends before the next pull. Return `⟨sent: count⟩` on end or forward a read failure. A closed destination stops the broadcast with `⟨closed: ⟨sent,replies⟩⟩` containing the number of complete rounds and all replies from the partial round. The caller closes the channels. |
| `⎕ s std.task.stream.ParallelMap ⟨limit,apply⟩` | Return a cursor. Each refill pulls up to the positive limit of scalar inputs sequentially, then runs the pure or request builder on each with `EachBounded`. Deliver publishable results in input order. A failed refill discards the incomplete block. |
| `⎕ s std.task.stream.Throttle ⟨timer,duration⟩` | Return a cursor that emits the first item, then drops items observed before the interval since the last emission has elapsed. The exact boundary is included. |
| `⎕ s std.task.stream.Debounce ⟨timer,duration,run⟩` | Give `run` a cursor emitting the last item after one quiet interval. Each new observation restarts the interval. Flush the pending item at normal end. |
| `⎕ s std.task.stream.Window ⟨count,timer,duration,run⟩` | Give `run` nonempty vectors of scalar items. Supply a positive count, a timer and duration, or both bounds. Start the interval at the first item and flush on the first bound reached or normal end. Count alone uses `Batch`. |

Time intervals use positive exact nanoseconds on the supplied monotonic timer. Timed grouping measures observations as the consumer pulls. It does not emit empty windows during idle periods. A failure ends the view without flushing pending values. Merge and timed grouping have one shared handoff slot and at most one additional read per producer. The client must consume the cursor inside its callback. Returning early cancels and joins outstanding producers. Input effects, including read-ahead, can remain visible. A timed wait checks readiness before consuming the slot so expiry cannot swallow the next event.

Broadcast uses backpressure. Drain destinations concurrently or provision enough capacity for the entire input. A receiver must not wait for closure while the sender is waiting for that receiver to free space.

A prefix predicate must be pure and return a scalar flag. Skipping and scanning retain the cursor and current state. They need no copy of the input. A filter or a skipped prefix may require many pulls, so put a bound on the upstream source when the input itself needs a limit.

```hapanta
Balance pair ← pair.state + pair.item
Positive x ← x > 0

"Read the first two balances after the opening entry" ⊨
    source ← std.task.stream.From 10‿2‿3‿¯8
    tail ← source std.task.stream.Drop 1
    deposits ← tail std.task.stream.TakeWhile ⟨test: Positive⟩
    balances ← deposits std.task.stream.Scan ⟨initial: 10, step: Balance⟩
    read ← ⎕ (balances std.task.stream.Take 2) std.task.stream.Collect 2
    read ≡ ⟨collected: 12‿15⟩
    next ← ⎕ source std.task.stream.Next ⟨⟩
    next ≡ ⟨item: ¯8⟩
```

### FoldUntil

1. Start with the supplied state. By default the initial value fixes its form. An explicit `state: u8[·]`, for example, admits a growing byte vector and checks the initial and subsequent values against that form. Before each pull observe cancellation.
2. On `item` evaluate `step ⟨state,item⟩` exactly once. `continue` holds the next state with the same form. `stop` holds a reply to return unchanged. No later input is requested by the fold.
3. On `end` return `⟨finished: state⟩` even if the source was empty. On `readFailed` return that alternative without publishing a successful partial sum. Stop replies must be disjoint from the coordinator's own tags.
4. The owner still closes the source. Reading a chunk into a bounded internal buffer is allowed. Reporting a decoding error beyond the last **requested** line or demanding another chunk after stop changes semantics.

A filter ahead of a take may skip arbitrarily many items. A take ahead of a filter limits **input**. A planner must preserve that distinction. Pull protocols provide backpressure. Also bound individual items, pending child work, retained batches and provider queues.

## Files and output

A files capability is rooted and restricted to specific operations. A unit argument to `List`, `Metadata` or `Walk` denotes the held root. Other paths are validated relative values. [Portable paths](values.md#paths-are-values-directories-confer-authority) are lexical inputs. The provider resolves against its held directory, enforces traversal and link restrictions at use time and fails closed if it cannot guarantee containment. A string prefix check is insufficient. Opening, listing, replacing and watching can require different grants.

| Request on `files` | Contract |
| --- | --- |
| `std.io.fs.WithRead ⟨path,run⟩` | Open a validated relative path for reading. Give `run` one borrowed source of nonempty byte chunks. Empty file immediately reports end. Return the callback reply, `openFailed` or the cleanup result. |
| `std.io.fs.List path` | Return `listed` with a positional vector of representable child names in scalar order, or `listFailed`. Enumeration order from the OS is not contractual. Never silently omit an unrepresentable entry. |
| `std.io.fs.Metadata path` | Return `metadata` with kind, size, attributes and times, or `inspectFailed`. Kind distinguishes regular file, directory, link and other. Size is `known` bytes or `unknown` with unit. No follow-on authority is conferred. |
| `std.io.fs.WithReplace ⟨path,run⟩` | Stage a new file under the same rooted provider. Supply a borrowed sink. A callback returning `publish` requests atomic visibility. `discard` requests no change. See the commit rule below. |
| `std.io.fs.ReadBytes ⟨path,limit⟩` and `ReadText` | Read the entire file through `WithRead`, checking the byte limit before appending each chunk. Return `bytes` or `decoded` respectively. |
| `std.io.fs.ReplaceBytes ⟨path,bytes⟩` and `ReplaceText ⟨path,text⟩` | Publish the complete input through `WithReplace`. Return `replaced` with a byte count on success, including zero for an empty replacement. |
| `std.io.fs.CreateDirectory path` and `CreateDirectories path` | With a managed root, create a directory or missing prefixes. An existing ordinary directory is acceptable. A file or link in the path stops creation. |
| `std.io.fs.Move ⟨from,to⟩` | Publish a file or directory within the same managed root. If the destination already exists, return `moveFailed` and leave it intact. The [desktop starter](../../../tools/starters/generation/project.hap) uses this operation to publish the complete project. |
| `std.io.fs.Remove path` | Remove one entry or empty directory. Return `removeFailed` for a nonempty directory. A managed root is required. |
| `std.io.fs.WithTempDirectory ⟨run⟩` | With a managed root, lend a generated relative directory name. Remove the tree after the callback returns, faults or is cancelled. Report cleanup failure on normal return as `closeFailed`. |
| `std.io.fs.ReplaceMany entries` | Stage up to 1,024 boxed records of relative text `path` and `bytes`. Return a `replaced` count or a failing index. On installation failure, attempt reverse-order rollback and retain the recovery directory if rollback fails. Concurrent readers can see partial changes. See [guarantees and recovery](../guides/system/operations.md#resolve-references-and-replace-a-group-of-files). |
| `std.io.WithLines ⟨path,run⟩` | Validate a relative path, use `WithRead` and lend a scoped line source. Optionally set `lineBytes` to lower the per-line limit. Return the callback reply or the specified path, open or cleanup alternative. |

The whole-file calls and `WithLines` take a validated path or relative text. Bad relative text returns `badPath` with a scalar offset before the provider runs. Opening, closing and publication keep the underlying scoped operations' failure alternatives. An unsuccessful write discards the stage and returns `discarded` with the write reply. Text is strict UTF-8. These calls preserve line endings and never insert a byte order mark. The provider's own quota still applies.

Read small files with an explicit limit. For example, `⎕ env.files std.io.fs.ReadText ⟨path: "settings.json", limit: 65536⟩` returns `⟨decoded: word⟩`, `⟨invalid: byteOffset⟩`, `⟨limit: 65536⟩`, or a file or read failure. For JSON, keep the bytes and pass them to [`DecodeWithin`](formats.md) to check structural limits as well.

`WithLines` rejects a bad path with `badPath` and its scalar offset before opening. Each line is `⟨number: ℤ,text: text⟩`. Numbers start at one. Use strict UTF-8 across chunk boundaries. Strip LF and an immediately preceding CR, keep other CRs. Return a final unterminated line once. No invented empty line after a final terminator. Empty file gives zero lines. A lone LF gives one empty line.

For example, `⎕ files std.io.WithLines ⟨path: "events.txt", run: Read, lineBytes: 4096⟩` allows 4096 bytes per line before LF, counting a CR if present. The limit must be an exact integer from 0 to 1048576 inclusive and defaults to 1048576. A bad limit fails the precondition before opening. At zero, a lone LF fits but CRLF exceeds the limit. Bad UTF-8 or an oversized line produces `readFailed` only when that line is demanded. Provider quotas still apply. The cursor expires when the callback returns. File errors use a closed operation tag with diagnostic text, without exposing surrounding paths or tokens.

### Whole sources and framed input

`⎕ source std.io.ReadAll limit` reads through the normal end of a source of nonempty byte chunks. It returns `⟨bytes: data⟩`, `⟨limit: limit⟩` when more input exists, or the upstream `readFailed`. It checks for another chunk at the exact limit, including zero. The first excessive chunk is consumed. Nothing is returned from a partial read. Use `ReadText` for the same check followed by one strict UTF-8 decode. Character boundaries may cross chunks.

A reader separates application frames from physical chunks. A complete frame in the first chunk follows the same path as one in the unread tail. Only a fragmented frame needs a collection of pending blocks. `⎕ source std.io.WithReader ⟨run: Receive⟩` lends a scoped cursor to `Receive`. Only that cursor should consume the source during the callback. A successful read leaves the unused suffix available to the next reader operation. On callback return, any buffered suffix is discarded and saved reader requests expire. The caller still owns the original source. When a complete frame is already buffered, the [reader](../../../library/packages/system/files/reader.hap) can return it directly. The state transition receives the cursor and read description separately. It creates a fragment list only when a read needs another chunk. For a frame split across chunks it accumulates the fragments under the same byte limit.

| Request on the reader | Reply |
| --- | --- |
| `std.io.ReadExactly n` | `bytes` for the requested length. `end` if a positive read starts at end, or `short` with `⟨received,required⟩` for a partial frame. |
| `std.io.SkipExactly n` | Same boundaries, returning `skipped` with the count and retaining no skipped data. |
| `std.io.ReadUntil ⟨byte,limit⟩` | `bytes` before the first matching `u8` delimiter. Consume the delimiter. A nonempty unterminated final field yields `tail` with its bytes, a clean end yields `end`. |
| `std.io.ReadUntil ⟨bytes,limit⟩` | Consume the first complete occurrence of a nonempty positional `u8` vector. Return the same tags as for one byte. A match can span any number of pulls. |
| `std.io.ReadAll limit` and `ReadText limit` | Include the unread suffix and read to the normal end with the supplied byte ceiling. |

Give `ReadUntil` either `byte` or `bytes`. The limit counts only the bytes **before** the delimiter. For example, `⎕ reader std.io.ReadUntil ⟨bytes: b"\r\n\r\n", limit: 8188⟩` accepts a complete head of up to 8192 bytes and leaves any prefetched body for the next read. An incomplete delimiter at end counts toward the tail. With a marker of length *m*, the reader carries at most *m − 1* possible delimiter bytes across pulls.

All lengths and limits are nonnegative exact integers. A zero-length exact read or skip consumes nothing. A zero-limit delimited field can still consume an immediate delimiter. On overflow the reader returns `limit` and remembers it. The same applies to a provider failure. Neither condition permits another frame to be misread from the remainder.

```hapanta
Chunk _ ← b"ID:12\nnext"
⎕ Receive reader ←
    ⟨bytes: header⟩ ↞ ⎕ reader std.io.ReadExactly 3
    ⟨bytes: value⟩ ↞ ⎕ reader std.io.ReadUntil ⟨byte: 10u8, limit: 2⟩
    ⟨decoded: rest⟩ ↞ ⎕ reader std.io.ReadText 4
    ⟨header: header, value: value, rest: rest⟩

"A single pull can contain several fields" ⊨
    source ← (std.task.stream.From [0]) std.task.stream.Map ⟨apply: Chunk⟩
    reply ← ⎕ source std.io.WithReader ⟨run: Receive⟩
    reply ≡ ⟨header: b"ID:", value: b"12", rest: "next"⟩
```

### Writes and replacement

- `⎕ sink std.io.Write bytes` writes the entire vector or returns `writeFailed` with `⟨accepted,reason⟩`. The count is the confirmed prefix in bytes. Zero-length input succeeds with zero. `written` carries the accepted count. A successful zero-progress byte write for nonempty input is invalid. If the underlying effect cannot be determined, return `uncertain` with the confirmed prefix. Never repeat an unconfirmed suffix automatically.
- `⎕ sink std.io.WriteLine s` writes UTF-8 bytes followed by a single LF with the same byte-count alternatives. `⎕ sink std.io.Flush ⟨⟩` reports `flushed` with unit, `flushFailed` with diagnostic text or `uncertain` with the confirmed count since the last flush. A flush to a sink makes no independent durability promise.
- `⎕ source std.io.Copy ⟨to,limit⟩` transfers bounded byte chunks in order to a supplied sink. Return `copied` with the count, `limit` with the bound or the first read or write failure. No implicit close or flush. Stop at the bound without another pull. A zero limit returns immediately with no pull or write. This is a prefix transfer. A pulled chunk can contain more than the remaining budget. The source owns the cursor and the whole chunk is consumed. No excess byte reaches the sink. For resumable transfers choose an explicit buffered cursor contract instead.
- `WithReplace` must close the staged file successfully before publishing. Report `replaced` with the callback payload only after the atomic switch is confirmed. Report `discarded` with the payload on clean discard, `openFailed`, `closeFailed` or `replaceFailed` for a known failure, and `indeterminate` if the outcome cannot be established. Never substitute delete-then-copy. Request a separate durability contract for power-loss guarantees. A host without atomic replacement must reject the facility.

## Concurrency is an operation

A **request description** can be freely composed within its lifetime. A coordinator receives descriptions or an explicit builder. These requests have no automatic frame lifting. Scope exit joins all children, including on failure. Cancellation is cooperative. A task waiting for an uncancellable host operation may outlive its deadline but may never escape a borrowed scope.

| Call | Inputs, order and completion |
| --- | --- |
| `⎕ std.task.Both ⟨north: a,south: b⟩` | Exactly two separately named descriptions whose success tag is `read`. Start both within the same scope. Await both ordinary replies. Two successes yield `complete` with unwrapped data under the original keys. Otherwise `failed` contains both original tagged replies under those keys. |
| `⎕ std.task.All jobs` | Positional vector of descriptions with a common reply form. Return a positional vector of **raw** replies in input order. Empty → typed empty. For unbounded input use a stream. Hapanta checks all boxed descriptions before scheduling. A dense vector of requests can pass directly to the scheduler. The scheduler may limit actual parallelism. |
| `⎕ std.task.Race jobs` | Return `⟨index,reply⟩` for the first ordinary completion, even a tagged error. Indices start at zero. Cancel and join the other children. |
| `⎕ std.task.FirstSuccess ⟨jobs,accept⟩` | Test each reply with a pure flag predicate. Return the first accepted `⟨index,reply⟩`. If none pass, return `⟨failed: replies⟩` in input order. |
| `⎕ timer std.task.Retry ⟨attempts,run,accept,backoff⟩` | Call the request builder with attempt numbers starting at one. Return `⟨success: reply⟩` when the pure predicate accepts or `⟨failed: reply⟩` after the positive attempt limit. Between attempts call `backoff` with `⟨attempt,reply⟩` and sleep for the returned nonnegative duration. Forward an unavailable timer. Faults and cancellation stop the loop. |
| `⎕ std.task.Once ⟨work,run⟩` | Lend `run` a `port.use` builder accepting unit. The first caller performs `work` once. Waiters and later callers share its raw reply. If it unwinds before publication, remaining callers fault. The operation expires with the callback. |
| `⎕ std.task.EachBounded ⟨items,limit,run⟩` | Positional vector, positive exact concurrency limit and request builder for one item. Start in increasing input order with at most `limit` outstanding, eventually producing the ordered vector of raw replies. Empty → zero starts. A limit of one is sequential. The library caps an exact positive limit at the item count before the host converts it to a worker count. |
| `⎕ timer std.task.Within ⟨duration,work⟩` | Establish a monotonic deadline. A nonpositive duration yields `expired` with unit before starting. Otherwise return `completed` with the raw reply if received before expiry. On expiry request cancellation and join before returning `expired`. If a timer cannot be established return `unavailable` before work. |
| `⎕ opening std.task.Using ⟨use,run,release⟩` | Perform `opening` once. Forward an unsuccessful reply. For `⟨opened: private⟩`, pass `run` a scoped `port.use` request builder that invokes `private Use input`. After a normal return, revoke the port and, if provided, run `private Finish reply` under the original deadline. Its result becomes the answer. Always revoke before calling `Release private` once, even on a fault or cancellation. A `closed` unit reply returns the client answer. A `closeFailed` reason preserves the answer alongside the reason. |
| `⎕ cell std.task.Update change` | Apply a pure monad to a snapshot and conditionally publish the result. Retry only on conflict. Return `committed` with the published value and revision, or `rejected` with unit. Retrying may evaluate the same transition more than once. |
| `⎕ initial std.task.WithMonitor ⟨step,run⟩` | Give the client a borrowed `port.use`. A pure dyad computes `state Step event` under exclusive access. Return `⟨reply: value⟩` to read, `⟨next: state, reply: value⟩` to publish and wake waiters, or `⟨wait: ⟨⟩⟩` to retry after the next publication. |

`Both` is the specific [two-reader convenience](../../guides/examples.md#concurrency). The names are supplied by the caller. It has no implicit idea of success for `saved`, `found` or user-defined replies. For heterogeneous effects use a locally defined request with explicit recovery. A normal failure alternative is data and does not silently cancel siblings. On a contract fault stop admitting new work, request cancellation of remaining children, join, and report the primary fault by logical input position among observed faults. See [scope exit](../maintainers/contracts.md#scope-exit).

An expired deadline says what the observer saw. It cannot certify that an external write did not happen. Timer faults after starting work require the same reconciliation as a lost reply. The implementation must provide a reliable timer once admitted or document a separate capability with an explicit indeterminate outcome.

Cell and monitor waits respond to cancellation and the enclosing deadline. Under a simulated clock, a timed group whose last runnable worker blocks on one of these waits reaches its logical deadline. A publication makes its waiters runnable before the publisher leaves the group. A runnable sibling can therefore satisfy a waiting receiver without advancing simulated time.

A monitor runs one pure transition at a time. Its step can run again after a wait. A waiting worker releases exclusive access and sleeps until a change, cancellation or deadline. A malformed step result faults without publication. To release a private resource with its final state, use `std.task.Using` with `step` in place of `use`. Only one may be supplied. The finish and release handlers see the last published value. See the [monitor example](../../specification/25-concurrency.md#waiting-for-a-revision).

The [channel](../../../library/packages/concurrency/tasks/channel.hap) accepts a positive exact capacity up to 2⁶³ − 1. Space is allocated as messages arrive. The first accepted message fixes the form, including shape and axis names. A full buffer delays sends. An empty buffer delays receives. Successful sends yield `sent` and messages leave in publication order as `item`. A close wakes all waiting operations. Further sends yield `closed` immediately. Receivers drain accepted messages before observing `closed`. Closing again also yields `closed`. There is no scheduling priority among concurrent producers or among concurrent receivers. A cancellation that wins before a commit leaves the queue unchanged. Messages follow ordinary value semantics, so a handle inside a message retains its original scope. A saved channel or request cannot be used after the client exits.

`q std.task.channel.TrySend value` returns `sent`, `closed` or `full`. `q std.task.channel.TryReceive ⟨⟩` returns `item`, `closed` or `empty`. Neither waits for capacity or data. A full queue rejects the offer before checking its form. `std.task.channel.Select queues` waits for any receive, including a drained closure, and returns `⟨index,reply⟩`. Losing checks cannot remove items. Other receivers may take a ready item first, in which case selection retries.

Race, FirstSuccess and Select accept one through 64 entries. Each contender must be able to start even when all other contenders block. Simultaneous completions have no tie-breaking guarantee. A child fault cancels siblings and propagates after joining. Cancellation cannot undo already completed effects.

For precedents see [structured task groups](https://docs.python.org/3/library/asyncio-task.html#task-groups), [monotonic clocks](https://docs.python.org/3/library/time.html#time.monotonic), [small I/O interfaces](https://pkg.go.dev/io) and [filesystem interfaces](https://pkg.go.dev/io/fs). The explicit tags and performance boundaries here are Hapanta choices.


## Bound a digest request

`source std.io.Hash ⟨algorithm,limit⟩` and `files std.io.fs.Hash ⟨algorithm,limit,path⟩` use the byte digest names. They return `digest` only after EOF. The inclusive byte limit admits an empty stream at zero. An oversized input returns `limit`, a negative budget gives `invalid`, and read failures propagate. The file variant scopes the relative path under the supplied file grant.

## Software deployment

The [installer](../../../tools/installer/README.md) uses `std.app.deployment` on Windows, Linux and macOS. A `deploy` grant gives an application permission to create new installation directories, execute staged software and persistently update your user PATH. Treat it as permission to run arbitrary software as your account.

| Receiver | Request | Result |
| --- | --- | --- |
| `env.deploy` | `Locations ⟨⟩` | Per-user `programs` directory and executable `suffix` |
| `env.deploy` | `Scan ⟨name, bytes⟩` | `clean` or `blocked` through Windows AMSI. Other hosts return `unsupported`. |
| `env.deploy` | `Stage destination` | `staged` with `token`, working `directory` and absolute `destination`, or `badPath`, `occupied`, `createFailed` |
| Stage token | `Place ⟨path, bytes, executable⟩` | Create one new relative file and missing parents. Returns `placed`, `badPath`, `createFailed` or `writeFailed`. |
| Stage token | `Run ⟨program, args⟩` | Run an executable placed at the stage root. Returns `captured` with status, stdout and stderr, `denied`, `invalid` or `childFailed`. Output is bounded to 1 MiB per stream and execution to 15 minutes. |
| Stage token | `Publish ⟨⟩` | Atomically rename the directory without replacing an entry. Returns `published` or `publishFailed`. |
| Stage token | `Discard ⟨⟩` | Clean up an unpublished stage. Returns `discarded` or `cleanupFailed`. |
| Stage token | `AddPath ⟨⟩` | Register a published directory for future terminals. Returns `configured` or `pathFailed`. |
