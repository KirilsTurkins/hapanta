# Storage and recovery

[Library](../../README.md) · [Guides](../README.md) · [std.storage](../../modules.md#storage) · [Storage packages](../../packages.md#storage)

Hapanta ships its own embedded engine and its own PostgreSQL client. The default development projects use a local `.hapdb` file. They need no database installation, service, network connection or extension. PostgreSQL is an optional remote service selected by an explicit address. Its server software is separate from the toolchain.

[Database providers](../messaging/brokers.md#query-plans) · [Database declarations](../../../../library/packages/storage/relational/db.hap) · [SQL](../../../../library/packages/storage/relational/sql.hap) · [Jobs](../../../../library/packages/application/jobs/jobs.hap) · [Operator entry](../../../../tools/starters/templates/backend/change.hap)

The volume format and commit rules are shared by Windows, Linux and macOS. On Unix, each reader holds a shared [file lock](https://man7.org/linux/man-pages/man2/flock.2.html) and a writer holds an exclusive lock. Use a local filesystem that supports this coordination. All writers must participate.

The Unix provider builds a new snapshot privately in the destination directory, syncs its frames and publication headers and [links the finished image](https://man7.org/linux/man-pages/man2/link.2.html) without replacing an existing name. It [syncs the directory](https://man7.org/linux/man-pages/man2/fsync.2.html) after publication. An indeterminate result requires inspecting the destination before retrying. Restore keeps the checked file open and verifies chunks against the original checksum pass as it reads them.

## Review and apply a schema

Create a [backend service](../../../../tools/starters/templates/backend/README.md) with `hapanta new backend service`. Run `hapanta db plan service` and review the proposed user table and its key. The operator program saves the checksum under `state/control/review.json`. `hapanta db migrate service` recomputes the plan and rejects stale approval. After a schema edit, inspect the new plan before migrating again. The application entry runs without a schema migration handle or a restore grant.

## Exercise recovery

After migrating the service, stop competing writers and create a backup. If you have registered a user, include that record in your recovery checks.

```powershell
hapanta db backup service
```

`db backup` writes `state/backup.hapdb` and the manifest `state/control/backup.json`. Retain the checksum separately. Both files and the expected checksum are needed for a later recovery. Store the files outside the live volume's failure domain. Treat backups as sensitive application data. A checksum detects changes to the bytes. Its value must come from a trusted copy.

```powershell
hapanta db restore service CHECKSUM
```

Substitute the 64 lowercase hexadecimal characters returned by the backup operation. Restore verifies the manifest, size, checksum and schema. It refuses to overwrite an existing destination. The recovered file is `state/recovered.hapdb`. Check the data and application invariants before switching traffic. There is no automatic promotion. For another backup or recovery drill use fresh destinations. Preserve any previous copies.

## Addresses and grants

| Grant | Meaning |
| --- | --- |
| `database=C:\data\app.hapdb` | The application store. Typed tables, queries, optimistic replacement and command receipts use this port. |
| `database=:memory:` | A process-local, in-memory store. Separate grants do not share this state. |
| `database=sql:C:\data\app.hapdb` | Also allow user SQL. `database=sql::memory:` is useful for isolated statements. |
| `queue=ADDRESS` | Enqueue tasks and claim work. The queue and database share the same address for an outbox. |
| `operator=ADDRESS` | Inspect work and replay a quarantined job with a current fence and a reason. |
| `journal=init:ADDRESS`, `journal=ADDRESS` | Initialize or reopen a persistent revisioned key store. |
| `migrate=ADDRESS` | Inspect a schema, apply a reviewed plan and create a backup. |
| `snapshot=FILE`, `snapshot=trusted:CHECKSUM:FILE` | Create a new image or reopen a selected image using a pinned checksum. |
| `recovery=ADDRESS` | Restore into a separate empty destination on the same provider. |

For an application with both `database` and `queue` grants, set `outbox: "database"` in its development profile to bind the two to the same storage. A single address override moves both. Conflicting settings and independent in-memory stores are rejected. The queue receives no raw SQL permission. `std.app.jobs.EnqueueIn` stages the work in the caller's transaction. The worker processes deliveries after commit. A retry can execute an effect again. Give each effect a stable business key and make redelivery safe.

The backend starter supplies `change.hap` for database administration. If your application uses a queue, supply a separate `jobs.hap` operator entry. For a project named `worker`, `hapanta jobs inspect worker` passes `inspect` to that entry and `hapanta jobs replay worker KEY FENCE "reason"` passes the replay arguments. Both commands supply the `operator` grant separately from the worker process.

## Local file format

A `Hapanta Data 1` volume contains two 4 KiB publication headers and append-only transaction frames. A writer flushes the frame before publishing the next header. An unpublished tail remains outside the last committed range. Each frame carries a checksum and the previous frame's digest. File locks coordinate processes. Readers hold a shared snapshot lock while a cursor is active. One writer holds an exclusive lock. Lock acquisition waits up to two seconds or the enclosing deadline, whichever comes first.

The engine keeps primary and secondary indexes and row addresses in memory. It reads row values on demand. A serialized row is limited to 64 MiB and a transaction frame to 256 MiB. Large ordered and grouped queries have additional budgets. Retained index and key space grows with cardinality. A live file grows with committed writes. Backups rewrite only the current schemas, indexes and live rows, including raw SQL tables, receipts and pending work. They leave the source file untouched. Recovery into a new volume is the current way to reclaim obsolete history. There is no automatic in-place vacuum, replication, page encryption or point-in-time recovery service.

The local SQL dialect accepts a subset of SQL. It includes table and index definitions, primary and unique keys, foreign keys with restricted or cascading deletion, inserts, updates, deletes, selection, inner and left joins, grouping, aggregate functions, ordering and bounded pages. Use a single statement and pass values in `params`. Use `std.storage.sql.Transaction` for transaction scope. Open a row cursor with `std.storage.sql.WithRows` and consume it inside the callback. A declared row form checks the result before application code uses it.

## Optional PostgreSQL service

[Native SHA-256 and HMAC](../../../../include/hapanta/detail/sha2.hpp) <!-- checkout -->

Select a service name, for example `database=pg:ledger` or `database=sql:pg:ledger`. The compiler selects Hapanta's wire client and the Windows transport for this address. An ordinary local storage program does not link that transport.

Set `PGSERVICEFILE` to the absolute path of a UTF-8 service file. Each selected section accepts only `host`, `port`, `user`, `dbname`, `sslmode` and `sslrootcert`. A typical section looks like this.

```ini
[ledger]
host=db.example.org
port=5432
user=ledger_app
dbname=ledger
sslmode=verify-full
```

The default port is 5432. The normal profile uses TLS with peer-name checks. `sslrootcert` may point to an absolute DER trust anchor path. Windows supports this profile with the generic credential `Hapanta/postgres/ledger` in Credential Manager. On Linux and macOS the current provider refuses remote profiles until TLS is available. The [SCRAM-SHA-256 client](https://www.postgresql.org/docs/current/sasl-authentication.html) accepts printable ASCII service passwords. It uses Windows CNG on Windows and first-party SHA-256 and HMAC on Linux and macOS. The wire client requests a 30-second statement timeout and a two-second lock timeout.

An isolated integration profile may instead select `pg:local:NAME` with a literal `127.0.0.1` or `::1` address and `sslmode=disable`. Only that profile accepts a test-process password from the environment. The automated PostgreSQL integration test starts and stops a separate, disposable server when the build supplies its executable directory.

PostgreSQL recovery images are scoped to the Hapanta-managed schema. They include managed table rows and internal metadata under a repeatable read. Recovery rebuilds a matching schema and inserts values into an empty destination. Provision database roles, permissions, server settings and recovery of any unrelated raw SQL tables separately. A PostgreSQL image cannot be restored as a local database, or vice versa.
