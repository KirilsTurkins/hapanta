# Launching a Hapanta application

[Library](../../README.md) · [Guides](../README.md) · [std.app](../../modules.md#app) · [Application packages](../../packages.md#application)

An application conventionally names `main.Main` in `package.hap`. The manifest can name another module such as `report.Main`. In a file the entry is a shared request with one argument. That argument contains the selected launch slots and any bundled resources. For example, `--resource settings=resources/application.properties` makes the file's bytes available as `env.resources.settings` without granting access to the filesystem. The following clock reader uses a clock grant.

[Storage roles](../storage/recovery.md)

```hapanta
⎕ Main env ⇐
    ⟨now: value⟩ ↞ ⎕ env.clock std.time.Now ⟨⟩
    ⟨formatted: stamp⟩ ↞ std.time.FormatInstant value
    printed ← ⎕ std.io.console.Print stamp
    0
```

Save the fragment as `clock.hap` and run `hapanta run clock.hap --grant clock`. The original console verbs and `std.app.process.Arguments` use the process's standard handles and argument list directly. Explicit `stdin`, `stdout`, `source`, `sink` and `argv` grant fields let a program pass them as values. These grants describe the application interface. The generated executable runs under the operating system account that starts it, with that account's OS permissions.

An integer in 0 through 255 or a record containing `status` sets the exit status. A record may carry `help` for standard output and `diagnostic` for standard error. Unit, `stopped`, `closed` and `completed` are successful results. An unhandled alternative reports its tag and exits with an error. Arguments for the application follow `--`. Tests run without the development profile.

## Choose a profile

`hapanta run DIRECTORY` and `hapanta build DIRECTORY` read the `development` record in `workspace.hap`. They fill in the requested slots with local defaults. An explicit `--grant` overrides the same slot. Use `--deny ROLE` to leave a declared slot out of the launch record. Supplying and denying the same slot is an error. These options also apply to `explain DIRECTORY`. A direct file invocation starts with no project defaults. Grant settings become part of the locally compiled program. Pass configuration names and paths only. Keep passwords, session values, credentials and private keys out of source, arguments and build products.

```powershell
hapanta new cli first
hapanta run first -- --version
hapanta run first --deny terminal
hapanta new desktop notes
hapanta build notes -o notes.exe
```

For example, a document generator can put its local packages and launch settings together in `workspace.hap` beside `package.hap`.

```hapanta file workspace.hap
⟨
    members: ["book" ⋄ "print"],
    development: ⟨grants: ["argv" ⋄ "stdout" ⋄ "files" ⋄ "system"], files: "manage:."⟩
⟩
```

Use `members: []` for a single package. The root package is included automatically. Running the project supplies the working directory and system access automatically. For a read-only check, `hapanta run generator --grant files=read:. --deny system -- -check` narrows file access and omits the system slot. Arguments after `--` go to the application.

A `files` grant without a setting still reads the project’s `input` directory. To use the working directory of the running program, set `files` to `read:.`, `replace:.`, `rw:.` or `manage:.`. The last setting permits changes and deletion under that directory. Use `--grant files=MODE:DIR` to select another directory. Check a project’s profile before running it.

The root profile applies only to the root application. In a workspace with several applications, use a list such as `development: [⟨member: "server", grants: ["gateway"]⟩ ⋄ ⟨member: "desktop", grants: ["window"]⟩]`. Each name must occur in `members`. A member can have one profile. Without a matching profile the compiler supplies no default launch slots.

The entry file and the launch profile are separate decisions. For example, `hapanta run notes` takes the window grant from [the desktop workspace](../../../../tools/starters/templates/desktop/workspace.hap) and the entry and icon from [the package](../../../../tools/starters/templates/desktop/package.hap). The backend starter uses its default state paths for database administration. For an external database, bind the migration and operator programs to the same deployment explicitly.

## Grant reference

Supply each slot at most once. Quote configurations with semicolons in PowerShell.

| Slot and example setting | Value or scope |
| --- | --- |
| `argv` | Text vector following `--`. |
| `stdin`, `source` | Pull bytes from standard input. |
| `stdout`, `sink`, `sink=stderr` | Write bytes to standard output or route a sink to standard error. |
| `clock`, `timer` | Read wall-clock time, or sleep and measure elapsed time with a monotonic clock. |
| `lifecycle`, `lifecycle=event:NAME` | Wait for a stop signal or an existing Windows event or POSIX named semaphore. |
| `files=read:DIR`, `files=replace:DIR`, `files=rw:DIR` | Read, publish staged replacements or combine the two under an existing directory. |
| `files=manage:DIR` | Also grant [directory changes, deletion, temporary entries, exclusive locking and in-place writes](../system/operations.md#stdiofs). |
| `system` | Read [host, process, resource, power and device observations](../system/operations.md#stdos) and [look up installed fonts](../media/audiovisual.md#find-an-installed-font). |
| `ipc=pipe:editor` | Open one [local endpoint](../system/operations.md#stdipc) by kind and name. |
| `serial=COM4` or `serial=/dev/ttyUSB0` | Open one [serial port](../system/operations.md#stdhardware) exclusively. |
| `user` | Read the process account name, security identifier and profile directory. |
| `terminal` | Read console dimensions and raw key events. A project can declare this role in its development profile for a [terminal interface](../ui/terminal.md). Use `--deny terminal` to omit the role for a directory launch. |
| `microphone`, `speakers` | Open the default input or output [audio device](../media/audiovisual.md#devices). Each direction needs its own grant. |
| `camera`, `screen` | Capture one camera frame or a desktop rectangle. Each source needs its own grant. |
| `env=LANG,REGION` | Snapshot an explicit list of process environment variables. |
| `analysis` | Use `std.dev.analysis` to receive input and inspect files, including unsaved dependencies. Used by the language server and linter. |
| `debug` | Use `std.dev.debug` to receive input, compile a local debuggee and supervise its execution. Used by the debug adapter. |
| `deploy` | Allow [software deployment](../../catalog/execution.md#software-deployment), including running staged executables and updating the user PATH. Only grant this to trusted installers. |
| `spawn=C:\tools\reader.exe` | Run the selected absolute executable with a supplied argument list and child environment. |
| `logger`, `meter`, `tracer` | Write bounded event, metric and span records to standard error. |
| `entropy` | Request up to 65,536 bytes from the OS random source. |
| `vault=TARGET` | Borrow one credential for the callback. Windows uses a generic credential, Linux a [session keyring entry](https://man7.org/linux/man-pages/man2/keyctl_search.2const.html) of type `user`, and macOS a [Keychain generic password](https://developer.apple.com/documentation/security/ksecclassgenericpassword) with service `Hapanta` and account `TARGET`. Missing or inaccessible values return `unavailable`. |
| `resolver=HOST` | Resolve one authorized name or address. |
| `spawn=set\|NAME\|PATH\|DIRECTORY` | Grant a record of [named programs](../system/operations.md#stdappprocess). Repeat the three fields for each program. |
| `network=connect:127.0.0.1:*`, `network=connect:[::1]:*` | Allow [WithConnection](../network/protocols.md) to select a TCP port on this loopback address. |
| `network=connect:HOST:PORT`, `network=listen:HOST:PORT` | Borrow a TCP stream or listener. Options include `bytes` and `ms`. |
| `network=udp:HOST:PORT`, `network=echo:ADDRESS`, `network=quic:HOST:PORT;alpn=NAME` | Select one destination for [datagrams, ICMP echo or QUIC](../network/protocols.md). |
| `network=udp-listen:ADDRESS:PORT` | [WithListener](../network/local.md) receives arbitrary datagrams and lends a sender-specific reply. Add `group` for membership or `send` for a fixed destination. [WithPeer](../network/protocols.md#dtls-13) uses the plain grant to pin the first sender. |
| `network=unix-listen:PATH` or `network=unix-connect:PATH` | [Unix-domain streams](../network/local.md#connect-local-processes) on one absolute socket path. Use a drive letter on Windows and a leading slash on Linux or macOS. |
| `network=tftp:HOST:PORT` | Pin the transfer port selected by the first reply from the granted host. |
| `secure=connect:HOST:PORT;upgrade=1` | Allow the XMPP STARTTLS exchange on one connection. Direct TLS and ordinary plaintext clients cannot use this grant. |
| `network=connect:HOST:PORT;passive=FIRST-LAST` or `secure=connect:HOST:PORT;passive=FIRST-LAST` | Limit the FTP data connection to the control peer and one port range. Add `upgrade=1` for explicit FTPS on a secure grant. |
| `network=connect:HOST:PORT;relay=FIRST-LAST` | Allow one [SOCKS5 UDP association](../network/protocols.md#proxy-tunnels) to the numeric TCP peer within the granted range. Use `relay=PORT` for a single port. |
| `secure=connect:HOST:PORT`, `secure=listen:HOST:PORT;cert=SELECTOR` | TLS 1.3 over TCP. An optional client `trust=FILE` selects a DER trust anchor for this port. |
| `client=ORIGIN`, `exchange=ORIGIN` | A client bound to a single HTTP or HTTPS origin. Use `exchange` for streaming or typed operations. |
| `server=ORIGIN`, `gateway=ORIGIN` | Serve low-level HTTP routes or run the application gateway. |
| `identity=PROFILE.json` | A local account mapping. Authentication requires HTTPS on a real listener. |
| `window`, `window=hidden` | Create native windows through Win32, AppKit or the X11 backend. Hidden windows support integration tests. |
| `picker`, `clipboard` | Grant the corresponding desktop integration independently of the window loop. |
| `database`, `journal`, `queue` | Application data, revisioned key-value access and work delivery. Each needs a storage address. |
| `migrate`, `snapshot`, `recovery`, `operator` | Separate administrative roles for schema changes, recovery and replay. See [storage](../storage/recovery.md). |

## HTTP and development identities

[Experimental TLS provider](../../../implementation/tls.md) <!-- checkout -->

An origin has a scheme, host and optional port. A listener can request port zero and print the assigned address with `;announce=1`. Plain HTTP is limited to loopback. Clients verify the peer name. A client can specify `;trust=FILE` for one exclusive DER trust anchor.

Windows uses Schannel. For a service, `;cert=THUMBPRINT` selects a certificate from the current user's Personal store. Linux and macOS use an experimental first-party TLS provider with a restricted certificate profile. A listener can select an owner-only file with `;cert=/absolute/path/chain.pem` or a provisioned credential by thumbprint. Use `;cert=development` for a temporary localhost listener. These features also apply to HTTPS clients, gateways and project connections.

| Setting | Meaning |
| --- | --- |
| `bytes`, `ms` | Bound the body size and operation time. Both client and server accept these. |
| `active`, `queue`, `rate` | Limit in-flight work, pending connections and admission rate. |
| `drainMs` | Set how long the server gives outstanding requests to finish on shutdown. |
| `requests` | Exit after handling a fixed number of requests. Useful for host tests. |
| `announce=1`, `diagnostics=1` | Publish the origin or enable listener diagnostics. |

The [backend starter](../../../../tools/starters/templates/backend/README.md) uses a local development identity. Create it with `hapanta new backend service`. Run `hapanta db plan service` and review the schema before running `hapanta db migrate service`. The application profile points to `state/accounts.json` inside the generated project. The profile contains account IDs, tenant names, subject names and grants. The `sid` field holds a Windows SID or a Unix ID such as `uid:501`. On Unix the account tool leaves an empty, private `.lock` file beside the profile to serialize edits. Protect this directory with operating system permissions.

1. Enroll the current user with `hapanta account add service`. This changes only the project's local profile. List or remove the enrollment with `hapanta account list service` and `hapanta account remove service`.
2. Run `hapanta run service` and navigate to `/_hapanta/sign-in` at the printed origin. The default certificate is generated for localhost for this run. Browsers will not trust it automatically. Check the printed fingerprint before using the page. A pre-provisioned localhost certificate may be selected with `HAPANTA_DEV_CERT`.
3. Approve only the challenge you initiated using `hapanta account approve service CODE` in a second terminal under the same operating system identity. The code expires after two minutes. Press **Sign in** on the original page. The development form never asks for a password.
4. Sign out or revoke the account to end access. Browser sessions reside in the running process. Restarting it requires a new sign-in.

For a separate native client that declares the `exchange` grant, use `hapanta run client --peer service`. A short-lived `state/connection.haplocal` file gives it the service address, instance identity and public certificate. The client checks that exact certificate and the localhost name. Each request receives its own local approval bound to the method and path. A browser cookie is unnecessary.

A separate `identity=PROFILE.json` configuration requires a provisioned TLS certificate. Windows checks local accounts with the logon API. macOS checks the local Open Directory record. On Linux, supply a separate application secret in the service's session keyring. Its name is `Hapanta/sign-in/<digest>/uid:<id>`, where the digest is the SHA-256 of the canonical profile path and the ID belongs to the local account. Use a random secret of at least 32 bytes. Never enter a Linux system password here. `hapanta account add PROFILE.json USER TENANT SUBJECT RIGHT` adds a mapping for an existing local account. Rights can include a resource, for example `plan.read@week-12`. This is a single-host profile. The automated tests use temporary project enrollment and challenge approval. They do not authenticate with a user's real password.

## Scope of the host

The desktop implementation uses Win32 controls, owner-data list views and GDI. A window does not grant file picking, the clipboard or arbitrary filesystem access. App code receives handles explicitly. A borrowed cursor, channel, session or file reader expires when its callback ends. Store results and application data in durable values.

The service implementation supports bounded HTTP/1.1 messages, event streams and WebSocket sessions. It has no built-in HTTP/2 or HTTP/3 transport. Treat generated projects as development examples. Before operating a service, select the intended identity, certificate, backups, access policies and limits, and qualify them under the intended load.

## Digest a file without loading it into memory

The same algorithm names work with byte vectors, open sources and files. Select `sha256`, `sha384` or `sha512` for [SHA-2](https://csrc.nist.gov/pubs/fips/180-4/upd1/final). The [fixed SHA-3 functions](https://csrc.nist.gov/pubs/fips/202/final) are `sha3-224`, `sha3-256`, `sha3-384` and `sha3-512`. The [BLAKE2](https://www.rfc-editor.org/rfc/rfc7693) names are `blake2s` for 32 bytes and `blake2b` for 64. `blake3` produces 32 bytes. For checksums use `crc32`, `crc32c`, `crc64`, `adler32`, `xxh32` or `xxh64`. Both [xxHash variants](https://www.ietf.org/archive/id/draft-josefsson-xxhash-00.html) use a zero seed.

The request `⎕ env.files std.io.fs.Hash ⟨algorithm: "sha256", path: "input.bin", limit: 1048576⟩` accepts up to one MiB from a relative path under a read grant. For an already open byte source, use `std.io.Hash` with the algorithm and limit. Both return `digest` at EOF. To branch from a common prefix, keep the state as a value.

```hapanta
"Finish a digest without consuming its prefix" ⊨
    ⟨state: seed⟩ ↞ std.bytes.hash.Start "crc32c"
    prefix ← seed std.bytes.hash.Feed b"1234"
    full ← prefix std.bytes.hash.Feed b"56789"
    (std.bytes.Hex std.bytes.hash.Finish full) ≡ "e3069283"
    (std.bytes.hash.Finish prefix) ≡ ("crc32c" std.bytes.hash.Sum b"1234").digest
```
