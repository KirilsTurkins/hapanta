# Read remote files over NFS or SMB

[Library](../../README.md) · [Guides](../README.md) · [std.net](../../modules.md#net) · [Network packages](../../packages.md#network)

The `std.net.nfs` and `std.net.smb` clients use explicit network grants. They exchange messages with a file server. They do not mount a volume into the operating system. Pass opaque handles unchanged and apply your own policy before interpreting a remote name as a local path.

## NFS version 3

[ONC RPC](https://www.rfc-editor.org/rfc/rfc5531.html) assigns each call a 32-bit transaction ID, `xid`. Choose distinct IDs for outstanding operations and pass the same request to `Reply`. [NFSv3](https://www.rfc-editor.org/rfc/rfc1813.html) uses a separate MOUNT service. Configure the MOUNT endpoint independently of the NFS endpoint. The library never follows a server-supplied address or automatically retries a write.

1. Send `⟨operation: "mount", path: "/export", xid: 1⟩` to the configured MOUNT endpoint. Check `reply.flavors` and keep `reply.handle`. An export handle can be up to 64 bytes.
2. On the NFS endpoint, send `⟨operation: "lookup", handle: volume.handle, name: "notes", xid: 2⟩`. Each lookup consumes one component. Use the resulting handle for the file.
3. Request `read` at a byte offset. Advance by the number of bytes actually returned. Stop when `eof` is true. Treat a zero-byte read without EOF as a lack of progress.
4. Send `unmount` with the export path to MOUNT when done.

```hapanta
"Read an NFS file with a large offset and check EOF" ⊨
    spec ← ⟨operation: "read", xid: 42, handle: 1u8‿2u8‿3u8, offset: 4294967297, count: 8⟩
    ⟨bytes: data⟩ ↞ std.net.nfs.Request spec
    (¯12 ↑ data) ≡ (std.bytes.Unhex "000000010000000100000008").bytes
    accepted ← (std.bytes.Unhex "0000002a0000000100000000000000000000000000000000").bytes
    body ← (std.bytes.Unhex "000000000000000000000003000000010000000361626300").bytes
    ⟨reply: reply⟩ ↞ spec std.net.nfs.Reply accepted , body
    reply.eof
    reply.bytes ≡ b"abc"
    ⟨mismatch: ⟨⟩⟩ ≡ ({43}⌾_.xid spec) std.net.nfs.Reply accepted , body
```

`⎕ env.network std.net.nfs.OverTcp spec` needs a `network=connect:server.example:2049` grant. It sends one record and reads up to 1024 fragments totalling at most 2 MiB. `OverUdp` uses `network=udp:192.0.2.7:2049` and one datagram per message. Choose small reads on UDP. `Frame` and `Unframe` handle stream record markers independently of procedure arguments.

```hapanta
"Preserve the following RPC record after a fragmented reply" ⊨
    data ← (std.bytes.Unhex "0000000261628000000163").bytes
    ⟨bytes: next⟩ ↞ std.net.nfs.Frame b"more"
    ⟨frame: first⟩ ↞ std.net.nfs.Unframe data , next
    first.bytes ≡ b"abc"
    first.rest ≡ next
    ⟨need: 1⟩ ≡ std.net.nfs.Unframe ¯1 ↓ data
```

The default credential is AUTH_NONE. For AUTH_SYS supply `auth: ⟨stamp, machine, uid, gid, groups⟩`. These values are claims made by the client. Use a protected network and enforce access on the server. RPCSEC_GSS and NFSv4 sessions are outside this profile.

| Task | Operations and fields |
| --- | --- |
| Inspect an object or volume | `getattr`, `access` with `mask`, `readlink`, `fsstat`, `fsinfo` and `pathconf` |
| Modify an object | `setattr`, `create`, `mkdir`, `symlink`, `mknod`, `link`, `rename`, `remove` and `rmdir` |
| Page through entries | `readdir` with `count`, or `readdirplus` with `count` and `maxCount`. Start at cookie zero. Carry the returned verifier and the last entry's cookie together. |
| Read or write | `offset` and either `count` or `data`, up to 1 MiB per operation. `write` defaults to `stability: 2`. Check the returned count, stability and verifier. Use `commit` for unstable data and compare verifiers. |

### Create and change objects

`setattr` changes only the supplied fields. Use `mode`, `uid`, `gid` and `size` for permissions, ownership and the new length. Set `access` or `modified` to `"server"` for the server clock or to `⟨seconds, nanoseconds⟩` for an explicit timestamp. To avoid a lost update, copy the last observed `changed` time to `guard`. The server rejects the change if the object changed in the meantime.

`create` defaults to `how: "guarded"` and fails on a name collision. Choose `"unchecked"` only when changes to an existing file are acceptable. An `"exclusive"` create takes an eight-byte `verifier` and no attributes. Reuse that same verifier only on retries of this operation. Set attributes separately after success. The default creation modes are 0700 for `mkdir`, 0600 for `mknod` and 0644 for `create` and `symlink`. Hapanta accepts the mode as a decimal integer. `mknod` takes `kind` of `"socket"`, `"fifo"`, `"block"` or `"character"`. Only the last two take a `device: ⟨major, minor⟩` record.

`mountNull`, `mount`, `dump`, `unmount`, `unmountAll` and `export` use the separate MOUNT service. `dump` returns boxed `entries` of `host` and `path` bytes. Each `export` entry holds `path` and a boxed vector of `groups`. The parser bounds paths to 1024 bytes, names to 255 bytes, the list to 8192 entries and groups to 1024 per entry. Treat these replies as data. They cannot authorize a connection to another host.

Handle `rpcError`, `authError` and `nfsError` separately. A remote refusal can be a valid response. A timeout after transmission leaves the outcome of a change uncertain.

### Keep one NFS connection open

Use `⎕ env.network std.net.nfs.WithConnection ⟨xid: 42, run: Transfer⟩` for a sequence of operations on one endpoint. Set optional `auth` once here. The callback receives a session. Each `⎕ session std.net.nfs.Call request` uses the next 32-bit transaction number, wrapping to zero. Omit `auth` and `xid` in these requests. A valid remote error permits the next call. A transaction mismatch or malformed reply ends the exchange.

| Scoped operation | Request and result |
| --- | --- |
| `Read` | Supply `handle` and `count`. Get `⟨read: ⟨bytes, eof⟩⟩` after the requested range or an explicit EOF. A nonempty short read advances the offset. A zero-byte reply without EOF returns `noProgress`. |
| `Write` | Supply `handle` and `data`. Get `⟨written: n⟩` after stable storage is confirmed. This overwrites a range and leaves bytes outside it intact. Use `setattr` separately to truncate. |
| `List` | Supply a directory `handle` and optionally `plus: true` for attributes and handles. Get boxed `entries` in directory order. The client sends back each page's last cookie with its verifier. It stops on a repeated cookie or an empty intermediate page. |

A read or write starts at `offset` zero by default and covers at most 16 MiB. Select `chunk` up to 1 MiB, default 65536. Use the server's `fsinfo` response to choose efficient read and write sizes. A range allows at most 4096 data requests. Directory `count` sets the per-page byte budget, default 32768. The entry `limit` defaults to 8192 and may be raised to 65536. A listing takes at most 1024 calls.

By default, `Write` requests file-stable writes. To batch durability checks set `stability: 0`. If a reply reports pending data or metadata the client checks the write verifier through the final [COMMIT](https://www.rfc-editor.org/rfc/rfc1813.html#section-3.3.21). A change returns `writeFailed` with `reason.verifierChanged`. Keep the original data until success. `acknowledged` counts accepted bytes and can include data the server later lost. An interruption can also leave an unacknowledged operation applied. Inspect the file before deciding how to recover.

```hapanta
"NFS reads use the returned count across short replies" ⊨
    ⎕ Part request ←
        request.offset = 10 : ⟨reply: ⟨bytes: b"one", eof: false⟩⟩
        request.offset = 13 : ⟨reply: ⟨bytes: b"two", eof: true⟩⟩
        ⟨unexpected: request.offset⟩
    session ← ⟨use: Part⟩
    ⟨read: result⟩ ↞ ⎕ session std.net.nfs.Read ⟨handle: b"obj", offset: 10, count: 8⟩
    result.bytes ≡ b"onetwo"
    result.eof
```

## SMB 2.1 over direct TCP

Grant `network=connect:server.example:445`. For a disk share, call `⎕ env.network std.net.smb.WithShare spec`. Each `⎕ share std.net.smb.Call request` sends one command on that connection and verifies the response. The [SMB2 protocol](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-smb2/) uses little-endian fields inside a direct TCP frame. The first message offers dialect `0x0210` and requires signing.

```hapanta
"Inspect a direct-hosted SMB negotiate packet" ⊨
    guid ← (std.bytes.Unhex "00112233445566778899aabbccddeeff").bytes
    ⟨bytes: message⟩ ↞ std.net.smb.Request ⟨operation: "negotiate", id: 0, guid: guid⟩
    (¯2 ↑ message) ≡ 16u8‿2u8
    ⟨bytes: data⟩ ↞ std.net.smb.Frame message
    ⟨frame: first⟩ ↞ std.net.smb.Unframe data , data
    first.bytes ≡ message
    first.rest ≡ data
```

### Borrow a signed share

Use a fresh GSS context for the intended service principal. Implement `authenticate` with that context. The library provides no Kerberos or NTLM credential provider. Every token is untrusted until the provider accepts the authenticated peer and the library checks the signed reply. Never accept a key from the remote server as proof of identity.

| Field in `WithShare` | Owner and lifetime |
| --- | --- |
| `guid` | Your 16-byte client GUID, distinct from a session identifier |
| `path` | UNC server and disk share, such as `"\\\\server.example\\docs"`. The grant chooses the actual endpoint. |
| `authenticate` | A request callback receives `⟨token, round, complete⟩`. At `complete: false` process the initial negotiation token or a continuation and return `⟨token: output⟩`. On `complete: true` process the final token and return `⟨key: sessionKey⟩` with the 16-byte signing key from the established security context. Return a failure instead if authentication fails. |
| `run` | A request callback receives a scoped share after authentication and tree connection. Send file operations with `Call`. Supply no `key`, `tree`, `id`, `session` or `multiCredit` in these requests. |

The share allows at most 16 authentication rounds. It serializes calls, tracks the credits the server grants and assigns the next message ID even after an authenticated error. A broken transport or signature invalidates the cursor. On return the library revokes the share and attempts `treeDisconnect` and `logoff` while the connection is usable. A failed cleanup returns `closeFailed`. The [file service fixture](../../../../library/tests/fixtures/network/filesystems.hap) exercises both layers with test tokens. <!-- checkout -->

### Control the session directly

With `⎕ env.network std.net.smb.WithConnection ⟨run: Browse⟩` the callback manages message IDs, credits and authentication tokens. Supply a client GUID, negotiate with ID zero, and retain the result's token and size limits. Use `sessionSetup` with an application-supplied SPNEGO token and the assigned session ID on subsequent steps. Set `multiCredit` from the negotiated LARGE_MTU bit for subsequent commands. Supply the verified 16-byte signing key to check the final setup response and for all established-session requests. Setup requests stay unsigned. A server may request another authentication step. The client rejects guest or anonymous access.

Use `treeConnect` with the UNC share path. The path never changes the granted endpoint. Keep the assigned `tree` for `create` and subsequent file calls. `create` opens an existing object by default. Names are relative to the share and use backslashes. Up to 65536 bytes can be read or written per call, subject to negotiated limits. Check the returned count on writes. Use `queryDirectory` for names, `queryInfo` for standard file information, `flush` before relying on remote persistence, then `close`, `treeDisconnect` and `logoff`. `echo` checks an established session.

```hapanta
"Encode a signed open with a UTF-16 filename" ⊨
    key ← [16] ▽ [42u8]
    spec ← ⟨operation: "create", session: 7, tree: 5, id: 2, key: key, name: "folder\\δ"⟩
    ⟨bytes: data⟩ ↞ std.net.smb.Request spec
    (120 ↓ data) ≡ std.text.utf16.EncodeLittle spec.name
    ⟨invalid: ⟨⟩⟩ ≡ std.net.smb.Request {"..\\key"}⌾_.name spec
    ⟨authenticationRequired: ⟨⟩⟩ ≡ std.net.smb.Request {b""}⌾_.key spec
```

The fixed key here is test data. Replies are matched by command, message ID, session and tree where applicable. A signature failure returns `unauthenticated`. Stop using that connection. `status` carries a server NTSTATUS. This synchronous profile uses one command per message, a 1 MiB frame limit and no SMB1 downgrade, compound requests or SMB3 encryption. Signing provides integrity. Use a private, protected network for confidentiality.

[Independent loopback peers](../../../../compiler/tests/app/network_filesystems_test.go) <!-- checkout -->
