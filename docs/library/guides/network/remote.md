# Run a remote command or transfer a file

[Library](../../README.md) · [Guides](../README.md) · [std.net](../../modules.md#net) · [Network packages](../../packages.md#network)

These clients use one configured peer per grant and keep file content in byte vectors. Choose SFTP for file operations on an SSH server. Choose FTPS for servers with an FTP control channel and a separate protected data channel. Reserve TFTP for an isolated, trusted network. File paths in requests refer to the peer. Writing local files requires a separate [filesystem grant](../system/operations.md).

## Pin an SSH server

Supply `network=connect:server.example:22;ms=15000` and `entropy`. Construct an identity record with `hostKey` (the 32 raw bytes of the server's Ed25519 public key, verified independently), `seed` (the 32-byte client private seed), `username` and `entropy: env.entropy`. Never derive the pin from the same unverified connection. Keep the seed out of source, logs, arguments and test reports.

The client implements a single session channel over [SSH transport](https://www.rfc-editor.org/rfc/rfc4253.html), with [ECDH P-256](https://www.rfc-editor.org/rfc/rfc5656.html), [Ed25519 signatures](https://www.rfc-editor.org/rfc/rfc8709.html), `aes128-gcm@openssh.com` and no compression. Use `Proposal` and `CheckProposal` to inspect compatibility before attempting an exchange. The example uses a deterministic cookie for a wire check. The live handshake obtains randomness from the entropy grant.

```hapanta
"Check the SSH key exchange proposal" ⊨
    cookie ← b"0123456789abcdef"
    ⟨payload: offer⟩ ↞ std.net.ssh.Proposal cookie
    offer[1…17] ≡ cookie
    ⟨accepted: true⟩ ≡ std.net.ssh.CheckProposal offer
    ⟨invalid: ⟨⟩⟩ ≡ std.net.ssh.CheckProposal ¯1 ↓ offer
```

Call `⎕ env.network std.net.ssh.Execute identity ∪ ⟨command: "uptime", limit: 8192⟩` with a trusted, fixed command. The remote shell may interpret special characters. Supply optional `input` as bytes, up to 1 MiB. The client writes stdin, sends EOF, and reads until channel close. The combined stdout and stderr limit is at most 16 MiB. Inspect `result.status` as well as `result.stdout` and `result.stderr`. A missing exit status is `¯1`. A nonzero exit is still a successfully delivered result.

`hostKeyRejected`, `signatureRejected` and `unauthenticated` stop processing. The client uses public-key authentication only. It has no password fallback, forwarding or session multiplexing. The client splits writes at the peer's packet and window bounds. A stalled write processes window adjustments and buffers up to 1 MiB of incoming channel data in at most 1,024 chunks. The connection grant still bounds time and traffic.

Both sides can initiate a [key change](https://www.rfc-editor.org/rfc/rfc4253.html#section-9). The client verifies the same host pin again and keeps the original session identifier. It renews keys after 32,768 protected packets in either direction by default, after 512 MiB of protected packet bodies, or near nonce exhaustion. Set `rekeyPackets` on the identity to an integer from 16 through 65,000. During a client-initiated exchange it can hold up to 128 authenticated application packets totalling 1 MiB. A hard `rekeyRequired` outcome ends the session. Reconnect and verify the outcome of any pending write before considering a retry.

## Open a shell

For an interactive [SSH session](https://www.rfc-editor.org/rfc/rfc4254.html#section-6), call `⎕ env.network std.net.ssh.WithShell identity ∪ ⟨run: Interact, terminal: term⟩`. For example, `term ← ⟨name: "xterm", columns: 80, rows: 24⟩` requests a pseudo-terminal. Omitting `terminal` keeps a byte stream. A terminal refusal yields `channelRejected` before the shell starts.

An optional `modes` vector contains unique `⟨opcode, value⟩` records. Use the [SSH terminal mode numbers](https://www.rfc-editor.org/rfc/rfc4254.html#section-8), for example `⟨opcode: 53, value: 0⟩` to turn off echo or `⟨opcode: 42, value: 1⟩` for [UTF-8 input](https://www.rfc-editor.org/rfc/rfc8160.html). Character settings take byte values. Flags take zero or one and speed settings take unsigned 32-bit values. The client adds the terminating zero opcode.

In `⎕ Interact channel`, perform these operations sequentially.

| Operation | Outcome |
| --- | --- |
| `⎕ channel std.net.ssh.Send input` | `written` counts the bytes sent, up to 1 MiB per call. |
| `⎕ channel std.net.ssh.Resize ⟨columns: 120, rows: 40⟩` | `resized` means the request was sent. A session without a PTY returns `noTerminal`. Optional `widthPixels` and `heightPixels` default to zero. |
| `⎕ std.net.ssh.EndInput channel` | `ended` sends EOF once. Later writes return `inputClosed`. |
| `⎕ channel std.net.ssh.Receive ⟨⟩` | A `data` chunk carries `bytes` and a `stderr` flag. Continue until `closed` carries the exit status. |

Output can follow input EOF. Keep reading until channel close. Leaving the callback early closes the channel and revokes its operations. Treat remote output as untrusted bytes before displaying terminal escape sequences. See the [interactive session fixture](../../../../library/tests/fixtures/network/remote.hap). <!-- checkout -->

## Use the SFTP subsystem

Use `⎕ env.network std.net.sftp.WithClient identity ∪ ⟨run: Fetch⟩`. The client negotiates [version 3](https://datatracker.ietf.org/doc/html/draft-ietf-secsh-filexfer-02) and lends `number`, `extensions` and the channel reader to the callback. Extension names and data remain bytes. The base operations cover open, close, read, write, attributes, directories, removal, rename, links and path resolution. Submit requests in order using `⎕ client std.net.sftp.Call request`. An ID is a 32-bit integer used to match the response. File offsets are 64-bit values.

```hapanta
"Read at a 64-bit SFTP offset and check the response ID" ⊨
    read ← ⟨operation: "read", id: 7, offset: 4294967296, handle: b"H", length: 3⟩
    ⟨bytes: packet⟩ ↞ std.net.sftp.Request read
    26 = ≢ packet
    reply ← (std.bytes.Unhex "0000000c670000000700000003414243").bytes
    ⟨data: b"ABC"⟩ ≡ read std.net.sftp.Reply reply
    ⟨mismatch: 7⟩ ≡ ({8}⌾_.id read) std.net.sftp.Reply reply
```

A whole-file callback can be as short as `⎕ Fetch client ← ⎕ client std.net.sftp.Get ⟨path: "report.csv", limit: 1048576⟩`. The result is `bytes`. The reader probes for EOF at the exact limit. `Put` accepts `⟨path, bytes⟩`, creates or truncates the file, and returns `written`. Both cap the file at 16 MiB, use blocks of at most 32 KiB and attempt to close a handle even after a transfer error. Treat `closeFailed` as a separate outcome. The upload is not atomic. For an application-specific SSH subsystem use `std.net.ssh.WithSubsystem` with `subsystem` and `run`. Within the callback, `Send` writes bytes and `Receive ⟨⟩` reads one chunk or the terminal status. [NETCONF](management.md) has its own client.

## Select FTP control and data channels

| Operation | Grant example | Client |
| --- | --- | --- |
| [FTP](https://www.rfc-editor.org/rfc/rfc959.html) | `network=connect:files.example:21;passive=41000-41100` | `⎕ env.network std.net.ftp.Transfer spec` |
| Implicit FTPS | `secure=connect:files.example:990;passive=41000-41100` | `⎕ env.secure std.net.ftp.TransferTls spec` |
| [Explicit FTPS](https://www.rfc-editor.org/rfc/rfc4217.html) | `secure=connect:files.example:21;passive=41000-41100;upgrade=1` | `⎕ env.secure std.net.ftp.TransferTls spec ∪ ⟨explicit: true⟩` |

Set `spec` to `⟨operation: "RETR", path: "report.csv", limit: 1048576⟩` for a download. `MLSD`, `LIST` and `NLST` also return `bytes`. Use `data` only with `STOR` or `APPE`. The result of an upload is `sent`. The default limit is 16 MiB and the maximum is 64 MiB. Control and data share the grant's time and transfer budgets. The defaults are anonymous credentials, binary transfer mode and `EPSV`. A server requiring `PASV` needs `passive: "PASV"` in the request. In either case the data socket connects to the numeric control peer within the granted port range, ignoring any alternative address.

```hapanta
"Parse an extended passive reply and preserve the next message" ⊨
    control ← b"229 Entering Extended Passive Mode (|||41008|)\r\n150 ready\r\n"
    ⟨reply: reply⟩ ↞ std.net.ftp.Reply control
    ⟨port: 41008⟩ ≡ std.net.ftp.Passive reply
    reply.rest ≡ b"150 ready\r\n"
    ⟨entry: file⟩ ↞ std.net.ftp.Entry "Type=file;Size=3; one file"
    file.name ≡ "one file"
    file.facts.name ≡ "type"‿"size"
```

Use `username` and `password` with a verified TLS peer. Cleartext FTP requires `allowCleartext: true` for custom credentials. Explicit FTPS waits for a successful `AUTH TLS` before sending credentials. Both FTPS modes require private data protection (`PBSZ 0` and `PROT P`). A refused upgrade or rejected certificate stops the transfer. Active-mode connections are outside this client.

### Work under one FTP login

Use `⎕ env.secure std.net.ftp.WithTls ⟨explicit: true, run: Session⟩` for a series of operations in an explicit FTPS session. For an implicit FTPS server omit `explicit`. A plain FTP grant uses `std.net.ftp.WithClient`. Supply credentials at login only. The client selects binary mode once and sends `QUIT` on release while the channel is synchronized.

Call `⎕ client std.net.ftp.Call request` from the session callback. The job's `operation` determines the response.

| Operations | Fields and result |
| --- | --- |
| `FEAT` | Get `features` with uppercase `name` and exact `parameters`. Check for [REST STREAM](https://www.rfc-editor.org/rfc/rfc3659.html#section-5) before relying on restart. |
| `SIZE`, `MLST` | Supply `path` to get a byte `size` or boxed `entries`. `MLST` also accepts the default directory. |
| `RETR`, `STOR` | Use the same fields as a single transfer. Set `offset` for a resumed binary transfer. For uploads, supply the remaining bytes only. |
| `APPE`, `MLSD`, `LIST`, `NLST` | Append bytes or retrieve a directory listing. Parse `MLSD` bytes with `Listing`. The 16 MiB parser accepts up to 8192 entries and requires the final CRLF. |
| `RENAME` | Supply `path` and `target`. The library validates both, then sends `RNFR` and `RNTO` together. |
| `CWD`, `MKD`, `RMD`, `DELE`, `MDTM` | Supply `path`. Inspect the successful control `reply`. |
| `PWD`, `CDUP`, `NOOP`, `SYST` | Take no path. Inspect the returned `reply`. |

A refused control command such as a missing file can leave the session usable. A failed transfer can leave a pending completion reply or restart marker. The client retires that connection and further calls return `closed`. Reconnect and check remote state before resuming.

```hapanta
"Discover restart support and parse a machine-readable listing" ⊨
    control ← b"211-extensions\r\n REST STREAM\r\n MLST Type*;Size*;\r\n211 End\r\n"
    ⟨reply: reply⟩ ↞ std.net.ftp.Reply control
    ⟨features: rows⟩ ↞ std.net.ftp.Features reply
    rows[0] ≡ ⟨name: "REST", parameters: "STREAM"⟩
    ⟨entries: items⟩ ↞ std.net.ftp.Listing b"Type=file;Size=3; one file\r\n"
    (⊃ items[0]).name ≡ "one file"
```

## Transfer small files with TFTP

Grant `network=tftp:192.0.2.7:69;ms=12000`. This permits launching the request at port 69 and then using the transfer port selected by that same host. [TFTP](https://www.rfc-editor.org/rfc/rfc1350.html) has no authentication or encryption. Verify file contents independently. Use `⎕ env.network std.net.tftp.Download ⟨name: "image", limit: 1048576⟩`. For `Upload` supply `data`. The optional `mode` is `"octet"` by default. In `"netascii"` mode the local convention uses LF and the client escapes a literal CR. The byte limit applies to the transferred representation.

```hapanta
"Negotiate a smaller TFTP block and restore local line endings" ⊨
    options ← [⟨name: "blksize", value: "1024"⟩]
    query ← ⟨op: 1, name: "notes", mode: "netascii", options: options⟩
    ⟨bytes: data⟩ ↞ std.net.tftp.Encode query
    ⟨packet: request⟩ ↞ std.net.tftp.Decode data
    offer ← ⟨op: 6, options: [⟨name: "blksize", value: "512"⟩]⟩
    ⟨settings: ⟨blksize: 512⟩⟩ ≡ request std.net.tftp.Negotiate offer
    ⟨bytes: b"a\nb"⟩ ≡ std.net.tftp.Local b"a\r\nb"
```

Options use decimal strings. The client accepts `blksize` from 8 through 65464, `timeout` in whole seconds from 1 through 255, `tsize` as zero for reads or the wire size for writes, and [`windowsize`](https://www.rfc-editor.org/rfc/rfc7440.html) from 1 through 64. A peer can ignore options and use the 512-byte default with a window of one. A short block completes a transfer, including a zero-length block after an exact multiple. `timeoutMs` defaults to 1000 and `retries` to 3, with at most 8 retries. The client backs off within the grant deadline and ignores duplicate acknowledgements in stop-and-wait mode. A remote ERROR returns `error` with the peer's code and text.

[SSH and SFTP session](../../../../library/tests/fixtures/network/remote.hap) · [FTP and TFTP transfers](../../../../library/tests/fixtures/network/transfers.hap) · [Loopback transfer tests](../../../../compiler/tests/app/network_transfers_test.go) <!-- checkout -->
