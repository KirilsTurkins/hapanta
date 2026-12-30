# System operations

[Library](../../README.md) · [Guides](../README.md) · [std.io](../../modules.md#io) · [System packages](../../packages.md#system)

The host supplies resources through launch grants. Archive codecs, wildcard matching and terminal control encoders
run in Hapanta without opening a device. All byte counts and offsets are exact
integers. A request returns a tagged reply. Use `↞` to propagate failures and
check error tags before using a result.

[System grants](../application/host.md#grant-reference) · [Storage and recovery](../storage/recovery.md) · [Files](#stdiofs) · [Memory mapping](#memory-mapping) · [Locks](#byte-range-locks) · [Archives](#stdioarchive) · [Processes](#stdappprocess) · [Console](#stdioconsole) · [Local communication](#stdipc) · [Hardware](#stdhardware)

## std.io.fs

Use an existing directory as the grant root. A file name can be relative text
such as `"logs/today"` or the value returned under `relative` by
`std.io.path.Relative`. The unit value `⟨⟩` selects the grant root for enumeration.
The host validates each component and opens it relative to a retained directory
handle. Links in a parent chain are refused. Keep untrusted writers out of a
managed directory when a sequence of operations must act on the same entry.

| Grant | Available operations |
| --- | --- |
| `files=read:DIR` | Read files, enumerate, inspect, watch, use read-only mappings and shared locks |
| `files=replace:DIR` | Publish staged file replacements |
| `files=rw:DIR` | Read and replace, including staged copies |
| `files=manage:DIR` | Also create directories, move, remove, update in place, create temporary entries, map for writing and lock exclusively |

For example, save this program and run it with `hapanta run logs.hap --grant files=manage:C:\scratch`
using a disposable directory. It appends a record, requests a file flush and reads back the first five bytes.

```hapanta
⎕ Main env ⇐
    ⟨created: _⟩ ↞ ⎕ env.files std.io.fs.CreateDirectories "logs/app"
    file ← "logs/app/today"
    ⟨written: _⟩ ↞ ⎕ env.files std.io.fs.Append ⟨path: file, bytes: b"ready\n"⟩
    ⟨flushed: _⟩ ↞ ⎕ env.files std.io.fs.Sync file
    ⟨bytes: data⟩ ↞ ⎕ env.files std.io.fs.ReadAt ⟨path: file, offset: 0, count: 5⟩
    data ≡ b"ready" : 0
    1
```

### Directory changes

| Request argument | Effect and success reply |
| --- | --- |
| `CreateDirectory "a"` | Make one directory, returning `created` or `exists` for an ordinary directory |
| `CreateDirectories "a/b"` | Create each missing prefix, returning `created` even if all exist |
| `Rename ⟨path: "a/b", name: "c"⟩` | Change just the leaf name, returning `moved` |
| `Move ⟨from: "a/c", to: "other/c"⟩` | Move under the same root without replacing an existing entry, returning `moved` |
| `CopyFile ⟨from: "one", to: "two"⟩` | Stream to a staged replacement. Return `copied` and the byte count after publication |
| `Remove "a"` | Delete a file, link itself or empty directory and return `removed` |
| `RemoveAll "a"` | Collect descendants before removing them in reverse traversal order, then remove the named entry |

The root cannot be removed. Multi-entry changes can leave partial progress on
failure or concurrent modification. `CopyFile` replaces its destination and copies
the bytes only. An unsuccessful read discards the stage. For scheduled work,
handle `badPath`, `openFailed`, `createFailed`, `removeFailed` and `moveFailed`
explicitly. A denied operation and an unavailable path can produce the same reply.

### Random access

`ReadAt` returns up to `count` bytes, including an empty vector at EOF.
`WriteAt ⟨path, offset, bytes⟩` overwrites an existing file.
`Truncate ⟨path, size⟩` sets its length. `Append ⟨path, bytes⟩` creates a missing
leaf. Changes are direct and can be visible even when the caller fails.
In-place updates refuse multiply linked files. The upper byte boundary is 256 MiB.

`WithFile ⟨path, write, run⟩` lends a sequential cursor. Bind its `read`, `write`
and `flush` verbs inside `run`. To inspect the final byte of a nonempty file,
call `⎕ cursor std.io.fs.Seek ⟨origin: "end", offset: -1⟩`, then perform
`Read 1` using the cursor's read verb. The other origins are `"start"` and
`"current"`. A successful seek returns `position` with the absolute offset.
Invalid offsets give `range`. Saved operations expire at callback exit.

### Creation, persistence and identity

With a `manage` grant, `WithCreate ⟨path, run⟩` lends the same writable cursor
only after exclusive creation. Existing names give `openFailed`. Other opens
are blocked during the callback. A failed callback can leave the new file.
Use the cursor's `flush` before returning or `Sync path` after close to request
a file flush. Neither operation guarantees directory entry durability.

`Sparse path` marks a file for sparse storage on supporting volumes.
`Zero ⟨path, offset, length⟩` clears a nonempty interval inside the current
length. Whole blocks may be reclaimed. Check `Identity path` for `sparse`,
`allocated` bytes, `links`, volume serial and the 16-byte file ID.
`SameFile ⟨left, right⟩` compares two observations. Names may change between
them. `Canonical path` returns the normalized relative spelling without
traversing reparse points. `Capacity ⟨⟩` reports `total`, `free` and
account-`available` bytes for this grant's volume.

- `HardLink ⟨from, to⟩` adds a new name to a single-link ordinary file.
  Remove the extra name before writing in place.
- `SymbolicLink ⟨path, target⟩` creates a file link to a sibling name.
  Windows may require symbolic-link privileges. `linkFailed` means creation
  failed. Check for a leftover entry on `cleanupFailed`. `ReadLink path`
  returns the stored target and relative flag without resolving it.
- `Attribute ⟨path, name⟩` reads an extended attribute. Linux and macOS use the `user.` prefix for application attributes.
  `SetAttribute ⟨path, name, bytes⟩` writes one or deletes it for empty bytes.
  Names accept 1–255 ASCII letters, digits, dots, underscores or hyphens.
  The filesystem can impose smaller limits or return `unavailable`.
- `std.os.permission.Descriptor` returns the Windows owner, group and discretionary ACL
  as `sddl` or a `posix` record with `uid`, `gid` and `mode`. `Check ⟨path, mode⟩` probes `"read"` or in-place `"write"` access.
  A positive observation reserves no access for a later operation.

### Discovery and notifications

- `Metadata path` returns `metadata` with kind, size, readOnly, hidden, link,
  directory, disk, created, modified and accessed. Size is tagged `known` or
  `unknown`. Times count 100 ns ticks since 1601-01-01 UTC.
- `Permissions ⟨path, readOnly⟩` changes the Windows read-only attribute on a file.
  Linux and macOS clear all write bits or restore the owner write bit.
- `Walk path` returns `walked` with root-relative names in sorted depth-first
  order. It excludes the starting directory and treats links as leaves.
  Filesystems without directory entry types require an additional metadata
  lookup per unknown entry. Both `Walk` and `Glob` return `limit` if the
  traversal would exceed 65,536 descendants or 128 path components. The
  count includes entries that fail the pattern.
- `Glob "**/report-?.csv"` returns `matched` names in traversal order. A question
  mark matches one scalar and a star matches zero or more within a component.
  A whole double-star component matches zero or more directories. Matching is
  case sensitive. Patterns are limited to 4,096 UTF-8 bytes.
- `Watch ⟨path, timeoutMs⟩` waits up to one hour for one batch of direct child
  changes. Each entry under `changes` has a name and a kind from `created`,
  `removed`, `modified`, `renamedFrom` and `renamedTo`. Rescan after `overflow`.
  Calls open separate watches, so changes between calls can be missed.
  Zero milliseconds polls once. An idle watch returns `timeout`.

## Resolve references and replace a group of files

`base std.io.path.Resolve reference` takes a validated relative directory or `⟨⟩` for the grant root. The reference is portable path text. Decode a URI path separately before resolving it. Empty and dot components are skipped. A parent component cancels the last segment. A reference starting with a slash or containing an invalid segment yields `invalid`. A parent beyond the root yields `outside`. Both errors give a scalar offset within the reference. Success returns `relative` with a validated path or `⟨⟩` for the root. This is a lexical operation. The filesystem provider still enforces the grant when opening a path.

To publish a pair of reports, prepare `first ← ⊂ ⟨path: "notes.md", bytes: ⊤ markdown⟩` and `second ← ⊂ ⟨path: "report.pdf", bytes: pdf⟩`. Call `⎕ files std.io.fs.ReplaceMany first‿second` with a managed root. Keep the parent directories in place and serialize other writers to the same targets.

- Supply up to 1,024 entries. Use relative text paths and byte vectors. `replaced` counts files. An empty batch succeeds with zero.
- `invalid` and `duplicate` identify a zero-based index before staging. The duplicate check uses Unicode case folding. `limit` reports the entry bound.
- The operation stages every new payload in a private directory on the same grant, moves existing regular files to backups and installs in input order. A failed stage or installation returns `failed` with the index after successful cleanup. Directory targets and links cannot replace regular files.
- If installation fails, cleanup retracts new files and restores backups in reverse order. A recovery failure can return `closeFailed` with recovery information. Preserve that directory and examine its backups before retrying. A failure during cleanup after the commit marker can leave the new files installed.
- Readers can observe intermediate states. A process or machine crash can leave missing or mixed editions and temporary entries. The operation provides no group atomicity, crash recovery or durability barrier.

[Batch recovery fixture](../../../../library/tests/fixtures/system/batchwrite.hap) <!-- checkout -->

### Temporary files and directories

`std.io.fs.WithTempFile` and `std.io.fs.WithTempDirectory` take a managed root and `⟨run⟩`. The callback
receives a fresh random relative name. Return durable data from the callback.
Cleanup runs on normal return, fault or cancellation, and a cleanup failure
on normal return gives `closeFailed`. A process crash can leave entries.
Do not move the temporary entry, change its permissions or reuse its name.

```hapanta
⎕ Main env ⇐
    ⎕ Use name ← ⎕ env.files std.io.fs.Append ⟨path: name, bytes: b"scratch"⟩
    ⟨written: n⟩ ↞ ⎕ env.files std.io.fs.WithTempFile ⟨run: Use⟩
    n = 7 : 0
    1
```

### Memory mapping

`std.io.fs.WithMapping ⟨path, write, run⟩` maps an existing nonempty file of at most 256 MiB.
The callback gets `read`, `write` and `flush` verbs. Read with `⟨offset, count⟩`,
write with `⟨offset, bytes⟩` and flush with unit. Offsets are relative to the file.
The view stays private and reads return copied byte vectors. Overruns return
`range` and read-only writes return `readOnly`. Both mappings and locks require
nonnegative integer offsets and byte vectors for writes. Flush changes explicitly before
returning. Mapping a file does not enforce its byte-range locks.

### Byte range locks

Call `std.io.fs.WithLock ⟨path, mode, offset, length, run⟩` with mode `"shared"` or
`"exclusive"` and a positive length. A conflicting lock returns `busy` immediately.
Use the callback's `read` and `write` verbs with absolute offsets within the locked
range. They use the locking handle. A shared lock permits reads only. Closing the
scoped handle releases its lock.

## std.io.archive

The [archive codecs](../../../../library/packages/system/archives) work in memory. Use `std.io.archive` for [ZIP](https://pkware.cachefly.net/webdocs/casestudies/APPNOTE.TXT) and ZIP64. [TAR, CPIO and 7z](#other-archive-containers) use the same boxed records with `path` and `bytes` fields.

| Check | Limit or behavior |
| --- | --- |
| Encoded input to `Extract` | At most 128 MiB |
| Output budget on the left of `Extract` | 0 through 64 MiB in total across all extracted files |
| Members | At most 4,096 regular files |
| Entry names | Relative paths up to 4,096 UTF-8 bytes, with up to 255 bytes per segment. The [name checker](../../../../library/packages/system/archives/members.hap) rejects traversal, case-folded duplicates and file/directory conflicts. |

Set `store: true` on a ZIP entry to preserve uncompressed bytes, for example on the first `mimetype` entry in EPUB and OpenDocument. By default the writer chooses DEFLATE only when it reduces the size. Extraction returns `path` and `bytes`.

Reading an archive with `std.io.fs.ReadBytes` requires a file grant. Extraction returns entries without writing them. Review the paths and select which files to publish under a suitable write grant.

```hapanta
"ZIP entries are bounded before publication" ⊨
    files ← [⊂ ⟨path: "docs/a", bytes: b"hello"⟩]
    zip ← (std.io.archive.Create files).bytes
    (5 std.io.archive.Extract zip).entries ≡ files
    ("limit" ⍙ 4 std.io.archive.Extract zip).exists
```

The regular-file ZIP profile supports stored or raw DEFLATE data, UTF-8 names,
optional data descriptors and CRC32. Creation uses a fixed date and keeps input
order. Supply `store: true` on an entry to skip compression, for example
when packaging the first `mimetype` entry in EPUB. Extraction checks local
and central names, sizes and checksums and returns only `path` and `bytes`.
Use `Create64` to force ZIP64 sizes, offsets and end records under the same
limits. `Extract` handles both directory widths, including a ZIP64 local
size pair with a ZIP32 directory as used by NumPy. Encryption, split
archives, directory records, symlinks and archive comments are outside this profile.

## Other archive containers

The [archive limits](#stdioarchive) apply to all three formats. For a `.tar.gz` file, first [decode gzip](../compression/codecs.md#single-call-codecs) with a budget for the TAR headers, padding and data. Then pass the decoded archive to `std.io.tar.Extract` with a separate budget for the file contents.

| Module | Operations and scope |
| --- | --- |
| `std.io.tar` | `Create` emits USTAR and adds a local PAX path for long or non-ASCII names. `Extract` reads V7, USTAR and local PAX path and size records, with a 64 KiB extended header limit. Global, sparse and GNU long-name records are outside this profile. |
| `std.io.cpio` | `Create` emits newc. `CreateCrc` adds unsigned octet sums. `Extract` checks alignment, terminal record and sums. The name `TRAILER!!!` is reserved. |
| `std.io.sevenzip` | `Create` and `Extract` use a plain 7z 0.4 header, one Copy folder per file, UTF-16LE names and unpacked CRCs. The reader also accepts single-file 0.3 and 0.4 headers with a Copy, LZMA or LZMA2 coder and optional timestamps and file attributes. Compressed headers, solid folders and encryption are unsupported. |

```hapanta
"Keep archive construction independent of transport" ⊨
    files ← [⊂ ⟨path: "α/hello", bytes: b"hello"⟩]
    tar ← (std.io.tar.Create files).bytes
    packed ← std.compress.gzip.Encode tar
    files ≡ (5 std.io.tar.Extract (4096 std.compress.gzip.DecodeWithin packed).bytes).entries
    files ≡ (5 std.io.cpio.Extract (std.io.cpio.CreateCrc files).bytes).entries
    files ≡ (5 std.io.sevenzip.Extract (std.io.sevenzip.Create files).bytes).entries
```

A path collision invalidates the archive even when each entry is acceptable on its own.

```hapanta
"Reject a case-folded name collision before creating a TAR" ⊨
    a ← ⊂ ⟨path: "docs/Readme", bytes: b"a"⟩
    b ← ⊂ ⟨path: "docs/README", bytes: b"b"⟩
    ⟨invalid: ⟨⟩⟩ ≡ std.io.tar.Create [a ⋄ b]
```

[Archive round trips](../../../../library/tests/cases/system/containers.hap) · [Truncation cases](../../../../library/tests/cases/system/container-prefixes.hap) <!-- checkout -->

## std.os

Grant `system` and use `⎕ env.system std.os.Info ⟨⟩`. The `info` record contains
platform, architecture, processArchitecture, cpuCount, pageSize, memory and
available. Counts refer to logical processors and memory sizes are bytes.

### Process, resource and device observations

Pass `env.system` and `⟨⟩` to these requests. A failed host query can return
`unavailable`. Measurements are snapshots.

| Request | Interpretation |
| --- | --- |
| `std.os.Timing` | Uptime in milliseconds and estimated Unix boot time in milliseconds. Wall clock corrections affect the estimate. |
| `std.os.process.List` | Up to 65,536 processes with PID, parent PID, executable name and thread count. IDs can be reused. |
| `std.os.process.Usage` | Current PID, creation time, user and kernel CPU ticks, resident, peak resident and private bytes. Times use 100 ns units. Linux reports resident anonymous memory for private bytes. macOS reports physical footprint. |
| `std.os.resource.Sample` | Idle, kernel including idle, and user ticks for the current processor group. |
| `std.os.resource.Limits` | Windows job or Linux control group limits and finite process address space bounds. Each bound is `limit` or `unset`. |
| `std.os.mount.List` | Assigned drive letters on Windows, mounted paths on Linux and macOS. Use the files grant for space queries. |
| `std.os.device.List` | Raw input devices. Mouse and keyboard counts or HID vendor, product, usage page and usage. |
| `std.os.power.Status` | AC state, battery flags, charge percent and remaining seconds. Each reading is `known` or `unknown`. |

For a CPU fraction use `first std.os.resource.Utilization second` on two
samples. A zero interval or reset returns `invalid`. To track load, supply
a runnable count from your scheduler to `previous std.os.resource.Load count`
every five seconds. Start with `0f64‿0f64‿0f64` for one, five and fifteen
minutes and pass back the returned `load` vector. The update uses three
binary64 values so the state stays the same size during long runs. Negative
or nonfinite averages and counts outside the exact integer range 0 through
2⁵³ return `invalid`. The sample describes the supplied scheduler.
`before std.os.power.Changes after` compares two status records and names
changes to `ac`, `battery`, `percent` and `sleepMs`. The last field counts
cumulative time asleep in milliseconds. An increase indicates a sleep and
resume between polls. The application chooses when to poll.

## std.os.user

Grant `user` and use `⎕ env.user std.os.user.Current ⟨⟩` for a `user` record
with name, domain, account identifier (`sid`) and home directory (`home`). On
Windows the identifier is a SID. On Linux and macOS it is `uid:` followed by
the numeric user ID and the domain is empty. The path
is informational. File operations still need a directory capability.

`⎕ env.user std.os.directory.Standard ⟨⟩` returns `config`, `data`, `cache` and
`runtime`. Windows uses roaming configuration and local data with `Cache`
and `Temp` children. Linux uses absolute XDG locations with user defaults.
macOS uses Preferences, Application Support and Caches under the user Library
and the process temporary directory.
Create the application-specific directories under a suitable file grant.

Read a granted snapshot with `⎕ env.env std.os.environment.Read ⟨⟩`. Pass a name instead of unit to receive `present` or `absent`.
`vars std.os.environment.Expand "%HOME%/%%"` substitutes names once. A double
percent emits one percent. Unmatched delimiters return `invalid` and an absent
name returns `missing`. The limit is 256 substitutions and 64 KiB of UTF-8.
Use `Run vars ∪ changes` to pass a locally modified snapshot to a callback.
The merged record can also serve as the environment of a child. Both
the original snapshot and the process environment stay unchanged.

## std.os.signal

Use the existing `lifecycle` grant. `Wait milliseconds` returns `timeout` or
`signal` with `"interrupt"` for Ctrl+C, `"break"` for Ctrl+Break and `"shutdown"`
for a supplied host event or a local request. `Notify ⟨⟩` requests a cooperative
stop on that listener. It does not terminate an arbitrary process. Shutdown
remains observable by later waits and `std.app.AwaitStop`. On Linux and macOS,
SIGINT, SIGQUIT and SIGTERM map to `interrupt`, `break` and `shutdown` respectively.
`lifecycle=event:NAME` observes an existing named semaphore `/NAME` on these hosts.

`⎕ env.lifecycle std.os.service.Run ⟨start, stop, timeoutMs⟩` runs a
foreground service. `start ⟨⟩` opens state under `opened`. The service waits
up to one hour for a signal and calls `stop state` on scope exit, including
timeout. Return `⟨closed: ⟨⟩⟩` from cleanup. This uses the application's
cooperative lifecycle and does not register with Windows Service Control Manager.

## std.app.process

Grant `spawn=ABSOLUTE_PATH` for one program. To run several tools, grant
`spawn=set|reader|ABSOLUTE_PATH|DIRECTORY|writer|ABSOLUTE_PATH|DIRECTORY`.
This exposes `env.spawn.reader` and `env.spawn.writer`. Each directory must
be absolute. An empty directory field selects the executable's directory.
Use up to 64 distinct names of up to 64 ASCII letters, digits or underscores,
starting with a lowercase letter. A child request cannot change either path.

Use `WithPipes ⟨args, run⟩` for interactive children. Supply `environment`
explicitly. The default `limit` is 65,536 bytes per stream and the default
`timeoutMs` is 10,000. Maxima are 1 MiB and one hour. For larger transfers
`WithPipes` accepts `streamLimit` up to 64 MiB in place of `limit`.
On Windows, `processor` selects an allowed logical CPU (0–63) before
the child's first instruction. Omit it to inherit the parent's affinity.

Existing callbacks receive exactly the first five operations. Add
`portVersion: 2` to the launch record to opt into the two additional
operations. On Linux and macOS these operations return `unavailable`.
The same version choice applies independently to each linked child.

| Operation | Reply |
| --- | --- |
| `write bytes` | `written` with count, `limit` if over budget or `closed` after EOF |
| `read "stdout"` or `read "stderr"` | Available bytes or `end` when the child has exited and the stream is drained |
| `closeInput ⟨⟩` | Close stdin and return `closed` |
| `wait ⟨⟩` | Close stdin and return `status` with the exit code |
| `terminate ⟨⟩` | Terminate the owned job or process group and return the child's status |
| `usage ⟨⟩` | On Windows, return `usage` for the live child or `closed` after exit |
| `program connect spec` | On Windows, run another granted child with stdin and stdout connected to the first child, keeping stderr separate |

The usage snapshot includes `pid`, `started`, `kernel`, `user`, `resident`,
`peakResident`, `privateBytes`, `cycles` and `processorMask`. Memory is in bytes.
Extract `Link ← child.connect`, then call `⎕ env.spawn.writer Link ⟨run: Peer⟩`.
The linked child's callback has its own lifetime. Its standard data streams
belong to the [direct connection](../../../../library/tests/fixtures/system/connected.hap).
Arrange one reader at a time when several
peers share a stream. The linked streams bypass host buffering and byte
accounting. The host can still exchange control messages with the original
child over stdin and stderr.

The host drains both output pipes while waiting or writing. The deadline is
checked during pipe operations. Reads can return partial application messages.
The scope closes the process group on exit. Use `⎕ env.spawn std.app.process.Run spec` to capture both output streams
and the status. For example, `⟨args: ["format"], stdin: data⟩` writes
the bytes, closes input and waits for exit. Check the `captured` tag
before reading `status`, `stdout` and `stderr`. A nonzero exit is still
a report.

[Launch limits](../../catalog/execution.md#launch-and-processes) <!-- checkout -->

## std.io.console

`ReadI32 ⟨⟩` and `ReadF32 ⟨⟩` read one line and separate words at ASCII
whitespace. A blank line produces an empty vector. Numeric input uses ASCII
minus. The floating reader accepts decimal exponents and preserves negative
zero. A malformed number faults with the first offending word. End of input
also faults.

With the `terminal` grant, `Dimensions ⟨⟩` reports visible rows and columns.
`ReadRaw milliseconds` temporarily disables line input, echo and processed
input, then returns one key record or `timeout`. The `key` record has
a UTF-16 code unit, virtual key code, repeat count and modifier bits in
`unit`, `virtualKey`, `repeat` and `modifiers`. Redirected handles give
`unavailable`. Keep one reader per console. A second raw read during an
active read or [terminal interface](../ui/terminal.md) returns `busy`.
Windows reads key-down events.
Unix terminals supply UTF-8 bytes. Non-BMP characters produce two successive
UTF-16 units. Escape sequences arrive as individual characters. The repeat
count is one and keys or modifiers without a known mapping are zero.

`Color 0` through `Color 255`, `Color ⟨⟩` (reset) and `row Cursor column`
return ANSI byte sequences. Coordinates start at one. Write the bytes to a
VT-capable sink with `std.io.Write`. These constructors need no terminal grant.

## std.ipc

Use a separate `ipc=kind:name` grant per program endpoint. Names contain
1–96 ASCII letters, digits, underscores or hyphens. The OS account and
object ACLs still apply. Agree on a private name with the other process.
The operations below lend callback-scoped handles. A failed open can return
`unavailable`. Using a different transport on that grant returns `denied`.

| Example grant | Use |
| --- | --- |
| `ipc=pipe:editor` | `pipe.WithServer ⟨run⟩` creates one local duplex byte stream. Poll `accept ⟨⟩` until `connected`. `pipe.WithClient ⟨run⟩` connects. Both sides use `read n` and `write bytes` up to 1 MiB. Handle `pending`, partial transfers and closure. |
| `ipc=shared:frames` | `shared.WithRegion ⟨size, create, run⟩` creates or opens a session mapping up to 16 MiB. Use `read ⟨offset, count⟩` and `write ⟨offset, bytes⟩` up to 1 MiB per call. Agree on size and synchronize separately. |
| `ipc=semaphore:gate` | `semaphore.WithPermit ⟨permits, run⟩` tries once, returning `busy` on contention. The first creator sets 1–65,536 permits. A normal scope exit releases the permit. Process termination can lose a permit. |
| `ipc=queue:notify` | `queue.WithReceiver ⟨run⟩` opens a datagram receiver. Poll `next ⟨⟩` for `pending` or `bytes`. `queue.Send bytes` submits one 1–424 byte datagram. Delivery is unacknowledged. |

On Linux and macOS the runtime uses a private directory `/tmp/hapanta-ipc-UID`
owned by the effective user. Ordinary pipe and queue names select Unix sockets
`pipe-NAME` and `queue-NAME` there. For names too long for the socket path,
use Hapanta at both ends. The runtime derives a short identifier from the open
registration. Shared regions use POSIX shared memory. File description locks
track live handles and permits, so the kernel releases a permit on exit. An
abandoned registration is reclaimed on the next open.

For anonymous child pipes use [WithPipes](#stdappprocess). For independent
processes frame pipe data with `std.ipc.local.Frame`. Pass accumulated bytes
to `Parse` until it returns `frame` with payload and `rest`. The four-byte
network length excludes the prefix and may be at most 1,048,572. `need`
counts additional bytes. `transport std.ipc.rpc.Call ⟨id, input, encode, decode⟩`
uses a four-byte unsigned ID at the front of the payload. `encode` returns
`bytes` and `transport.exchange` returns one complete framed reply under
`bytes`. Only a matching ID reaches `decode`. The server calls
`⎕ service std.ipc.rpc.Reply wire` with a decoder returning `input`, a
request handler returning `reply` and an encoder returning `bytes`. Each
encoded body can occupy up to 1,048,568 bytes. Reject trailing bytes before
calling the handler. Encoding a reply can still fail after processing a request.

`std.ipc.bus.Method ⟨serial, path, destination, member⟩` encodes an
argument-free [D-Bus v1](https://dbus.freedesktop.org/doc/dbus-specification.html)
call with a nonzero unsigned 32-bit serial and ASCII byte vectors. Supply a
well-known or unique destination and optionally `interface`. Paths accept
up to 4,096 bytes and other names up to 255 bytes. The local path and
interface reserved by D-Bus are rejected. The writer emits little-endian
messages. `Parse` splits a message up to 1 MiB in either byte order. It
checks the fixed header and alignment padding. Interpret the opaque
`fields` and `body` according to `little`, `kind` and `flags` and validate
each variant before using it. Feed `rest` to the next call.

```hapanta
"Encode a call to the bus and preserve a coalesced message" ⊨
    bus ← b"org.freedesktop.DBus"
    call ← ⟨serial: 1, path: b"/org/freedesktop/DBus", destination: bus, interface: bus, member: b"Hello"⟩
    ⟨bytes: data⟩ ↞ std.ipc.bus.Method call
    ⟨message: message⟩ ↞ std.ipc.bus.Parse data , data
    message.little ∧ message.serial = 1
    message.rest ≡ data
```

On a new connection, `⎕ transport std.ipc.bus.Authenticate ⟨identity, guid⟩`
performs EXTERNAL authentication for a nonempty identity and expected
16-byte bus GUID. Provide `line` to send a request and read one bounded CRLF
line under `bytes`, and `send` returning `written` for BEGIN. Close the stream
on failure. The caller supplies the transport and interprets variants.

## std.hardware

See [Modbus, BACnet/IP and OPC UA](industrial.md) for device addressing, correlation and examples with simulated devices.

Use `⎕ env.serial std.hardware.serial.WithPort spec` with a grant for one
device, such as `serial=COM4` on Windows, `serial=/dev/ttyUSB0` on Linux or
`serial=/dev/cu.usbmodem101` on macOS. Select the actual device node. The
POSIX provider rejects a final symlink and takes a nonblocking advisory lock.
Supply `baud` (1–4,000,000), `bits` (7 or 8), `parity` (`"none"`, `"odd"`
or `"even"`), `stop` (1 or 2), `timeoutMs` (1–60,000) and `run`.
The callback gets `read n` and `write bytes` with a 64 KiB maximum.
Handle short transfers and read timeouts. Close restores prior settings.

Build the request PDU with the appropriate Modbus operation and pass it
to `std.hardware.modbus.Call`. The [industrial guide](industrial.md#modbus-data-and-framing)
shows how to implement `exchange` or frame and match a reply explicitly.
`std.hardware.can` handles
16-byte little-endian classic SocketCAN data frames with up to eight bytes.

`⎕ env.system std.hardware.usb.List ⟨⟩` returns up to 4,096 present USB
device IDs, possibly several for a composite device. Windows uses Plug and
Play identifiers. Linux and macOS report vendor and product IDs with a host
location or registry identifier. These values can change between boots. An ID
grants no access. Supply a controller for transfers.

| Module | Contract |
| --- | --- |
| `usb` | `Descriptor` splits a descriptor stream. `Setup` encodes the eight setup bytes. `Control` calls `control ⟨setup, data⟩` and checks the returned `bytes` against transfer direction and length. |
| `hid` | `Report ⟨id, size, data⟩` pads to the fixed size including the ID. `Parse` preserves the padded data. Use ID zero for unnumbered reports. |
| `bluetooth` | `Command` packs an H4 controller opcode and parameters for Classic or LE. `Event` splits an H4 event. `Advertising` consumes one LE length/type/value field. |
| `gpio` | A bank supplies `count`, `read line` returning `high` and `write ⟨line, high⟩`. `Read` and `Write` translate `activeLow` for a logical pin. |
| `i2c` | `Transfer ⟨address, write, read⟩` uses a non-reserved seven-bit address. The controller's `transfer` performs one transaction with a repeated start for a combined read. |
| `spi` | `Exchange ⟨mode, hz, command, read⟩` passes polarity, phase, frequency and bytes to `transfer`. The provider holds chip select through the command and dummy clocks. Both bus providers return `bytes` of the requested length. |
