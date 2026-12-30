# Giga support desk contract, version 3

Every language implements a single support desk with two HTTP controllers. The **ticket controller** signs in users, enforces ticket permissions and coordinates durable changes through H2. The **watch controller** manages a live subscription index and matches incoming event descriptions while a ticket transaction is in flight. A watch is temporary. It has no database row.

| Case | Active clients | Small | Standard | Unit of work |
| --- | ---: | ---: | ---: | --- |
| `tickets` | 1 | 64 requests | 512 requests | Send one ticket request and read its response. |
| `live_desk` | 2 | 128 requests | 1,024 requests | Send a ticket request and a watch request, then wait for both replies. |

Version 3 varies the request and response representations independently. Both clients use JSON and XML on a persistent connection. The operation sequence, SQL trace and committed rows stay the same as in version 2. Concurrent runs interleave one independent watch exchange with each ticket exchange. An [untimed barrier](#untimed-checks) verifies that the application can progress on the second connection during an outstanding SQL command.

Use the [wire contract](#2-http11-wire-contract), [route table](#3-routing-and-errors), [identity rules](#4-authentication-and-authorization), [domain model](#5-domain-model-and-transactions), [SQL protocol](#6-h2-and-the-jdbc-channel), [dataset](#7-dataset-and-conformance) and [timing rules](#8-replay-and-measurement) together. The [operator guide](README.md) explains how to build, inspect and reproduce a run.

## 1. Conformance and isolation

The [six implementations](README.md#find-the-same-layer-in-each-implementation) share one [project layout](README.md#project-layout). Each language directory contains `resources/` and `src/` side by side. The `src/desk/` directory has eight direct children. Put the main entry point in `app/`, the listener in `api/`, both HTTP handlers in `controller/` and the remaining modules in `codec/`, `domain/`, `repository/`, `security/` and `service/`. Under `domain/`, place commands and ticket rules in `tickets/`, and filters and watch rules in `watches/`. Keep shared identity and failure types in `domain/`. Preserve these paths when staging compiler inputs. File extensions, capitalization, headers and package declarations follow the language.

Run each application as its own process. The same executable must run both profiles. Compile the real modules and translation units. Use the language's standard library, with host OS calls for missing facilities such as sockets or cryptography. Implementations must not invoke one another or delegate application decisions to the driver. They receive neither a case identifier nor a list of expected results. Caching responses, authentication decisions, decoded tokens or table rows between requests is forbidden.

The driver supplies two 64-character ASCII strings as the first and second program arguments. Use their ASCII bytes directly as separate keys for JWT signing and login proofs. A test clock reads **1700000000** Unix seconds throughout the replay. These keys, the clock and all account credentials are deterministic, public fixtures. The system is for local benchmarking only.

Bind IPv4 loopback on an OS-selected port and announce `READY <decimal-port>\n` on standard error once. Accept **two persistent TCP connections** on this listener before the first replay. The runner opens both even for `tickets`. In this profile it completes the spare socket’s teardown immediately, before conformance, so no unused reader waits through warm-up. Disable Nagle's algorithm on client and server where supported. Route by method and path on either socket. Both clients use the same credentials and the same process. A server must not serialize the entire application behind a request lock. It may serialize access to the shared JDBC channel. Only one ticket request can be outstanding, so no SQL multiplexing is required.

At teardown, each client sends one untimed `GET /v1/summary` without credentials, with `Connection: close` and zero body length. Reply with 401 on each connection. Release its watches when it closes. Stop after both clients disconnect. All active sockets are closed after the last audit. A framework without a peer EOF notification may stop after completing both final responses. Standard input and output are reserved for the [JDBC channel](#6-h2-and-the-jdbc-channel).

### Packaged configuration

Each implementation includes `resources/application.properties` in its deployable artifact. The build stages the six files with LF line endings, checks them for byte equality and includes them in the source fingerprint. The [build guide](README.md#packaged-configuration) describes each language’s packaging mechanism. The benchmark file contains the following ASCII line with one final LF.

```properties
watches.limit=4
```

1. The application reads its own bundled bytes and parses the setting once, before binding the listener or announcing `READY`. Pass the parsed value into each connection's subscription service. The runner supplies no parsed setting on the command line, in the environment or through the JDBC pipe.
2. The file format is a restricted properties profile. Require exactly one `watches.limit=` assignment with a canonical decimal integer from 1 through 32. Accept no final line ending, LF or CRLF. Reject extra lines, whitespace around the key or value, comments, signs, leading zeroes, escape sequences and unknown keys. A missing or invalid setting ends startup with a nonzero exit status and a diagnostic on standard error.
3. The reference workload requires **4**. At that capacity the [overlap check](#untimed-checks) must reject the fifth distinct watch. A separate build with **1** must reject the second distinct watch, allow a replacement and free the slot on deletion. Both connections enforce the limit independently.
4. The built program must run from an empty directory after the source properties are removed. A change to the file takes effect only after a rebuild. Compilation, startup, configuration loading and warm-up all precede timed requests. Checking the configured limit on each PUT is part of request processing.

## 2. HTTP/1.1 wire contract

Requests use ASCII, CRLF line endings, at most one outstanding request **per connection**, no pipelining, compression, chunking or trailers. A request has an origin-form path with no query, the HTTP/1.1 version, `Host: desk.test`, optional `Authorization`, `Content-Type` and `Accept` fields, and exactly one decimal `Content-Length`, even when zero. A blank line precedes the body. The body contains exactly the declared number of bytes, with no trailing newline. Header names are case insensitive. Read across TCP fragment boundaries. The corpus limits headers to 8192 bytes and bodies to 4096 bytes. No request path contains percent-encoded characters, dot segments or consecutive slashes. The only optional request fields are the three listed above and `Connection` on the teardown request. A broken transport or invalid framing is a failed replay. Servers may close an out-of-contract connection.

### Representation selection

Choose the response type for **every request** before dispatch. The client's `Accept` field applies to success, errors, reads without bodies and deletes. Never carry the previous choice across a connection. A client on another socket has its own choice.

| Request `Accept` | Response `Content-Type` | Effect |
| --- | --- | --- |
| Absent, `*/*` or `application/json` | `application/json` | Dispatch normally. |
| `application/xml` | `application/xml` | Dispatch normally. |
| Any other value in the corpus | `application/json` | Return 406 and `{"error":"not_acceptable"}` immediately. No SQL or watch access. |

Independently, `Content-Type` describes what the caller sent. A POST or PUT accepts exactly `application/json` or `application/xml`. A missing or unsupported type gives 415 after the routing and access checks. A supported type with a mismatched or invalid document gives 400. Never try the other decoder after a parse error. GET and DELETE have a zero-length body and no `Content-Type`.

This benchmark uses a single media value per field with the exact spelling above. It sends no quality weights, lists, media parameters, repeated fields or empty header values. Header names are case insensitive, including `accept` and `authorization`. The two representations have the same fields, domain rules, SQL effects and error codes. A JWT always contains the same compact JSON claims, including when a login response wraps it in XML.

### Wire example

The client sends JSON, asks for XML and omits the bearer token. Each line break below represents CRLF except after the body.

```http
POST /v1/tickets/42/claim HTTP/1.1
Host: desk.test
Content-Type: application/json
Accept: application/xml
Content-Length: 21

{"op":7,"revision":1}
```

Authentication fails before the body is evaluated. The server still honors `Accept`.

```http
HTTP/1.1 401 Unauthorized
Content-Type: application/xml
Content-Length: 51
WWW-Authenticate: Bearer realm="desk"

<response><error>unauthenticated</error></response>
```

The displayed header order and capitalization define the **canonical response**. Each reply must have exactly one `Content-Type` field with the negotiated value, exactly one canonical decimal content length, and the challenge above for 401 only. Use a single space after each colon. The wire may vary the header order and the case of field names. An HTTP library may supply one `Date` header in IMF-fixdate form. The runner checks its syntax and excludes this wall-clock value from comparison. Reject duplicate or unexpected headers, incorrect length, transfer encoding, a connection preface or extra bytes. The teardown may include `Connection: close` and is outside the dataset.

The runner reconstructs the canonical envelope only after reading the complete response. Compare the exact status line, field values and body bytes including the document spelling and token. Hash the concatenated canonical responses without additional separators. Hash request bytes including the original header capitalization. In the concurrent case, hash requests and responses in dataset order (ticket, watch) regardless of send or completion order.

### Shared scalar rules

Use the order in the [route table](#3-routing-and-errors) and [reply examples](#5-domain-model-and-transactions). All fields are required exactly once. Invalid input includes missing, extra, duplicate or reordered fields, wrong types, out-of-range values and trailing bytes. Parse and validate every scalar before using it. Bind SQL parameters separately.

| Field | Accepted spelling |
| --- | --- |
| ID, operation number, revision | Decimal integer in 1 through 999999, no sign or leading zero |
| Priority | One digit from 1 through 5 |
| Key | Exactly 64 lowercase hexadecimal characters |
| State | `open`, `claimed` or `resolved` |
| Title | 1 through 60 ASCII letters, digits, spaces, periods or hyphens, preserving every space |
| Agent and counts in a response | Unsigned decimal integers, including `0` |

### JSON profile

Use one compact object without whitespace between tokens, string escapes or nested objects. Quote text fields. Leave integers unquoted. Only a successful watch match carries an array, under the single key `ids`. The remaining sections use JSON to specify field names, types and order for both representations.

### XML profile

Send exactly one `<request>` root. Return exactly one `<response>` root. Each field is an element whose name matches the JSON key. Use the same scalar spelling without quotes. Names are case sensitive. The permitted scalar alphabet requires no XML escaping. The only list is a match response, whose `ids` element contains one `id` per result in ascending numeric order. Write the start and end tags even for an empty list.

| Purpose | Complete XML example |
| --- | --- |
| Create | `<request><id>42</id><op>7</op><priority>3</priority><title>Late delivery</title></request>` |
| Claim, resolve or reopen | `<request><op>8</op><revision>1</revision></request>` |
| Save or match a filter | `<request><priority>2</priority><state>open</state></request>` |
| Ticket | `<response><agent>0</agent><id>42</id><owner>11</owner><priority>3</priority><revision>1</revision><state>open</state><title>Late delivery</title></response>` |
| Summary | `<response><claimed>0</claimed><open>1</open><resolved>0</resolved></response>` |
| Watch | `<response><id>10</id><priority>2</priority><state>open</state></response>` |
| Two matches | `<response><ids><id>9</id><id>10</id></ids></response>` |
| No matches | `<response><ids></ids></response>` |
| Error | `<response><error>stale_revision</error></response>` |

For login use `<request><id>11</id><key>K</key></request>` and `<response><token>T</token></response>`. Substitute the actual 64-character credential for `K` and the compact token for `T`. The [exported fixture](README.md#run-it) includes both complete values.

Reject attributes, namespaces, empty-element shorthand, declarations, processing instructions, comments, DTDs, entity or character references, CDATA, nested request fields, mismatched tags and whitespace outside scalar text. No external resources may be resolved. Exact re-encoding after typed parsing or a reader for this restricted grammar can enforce the same byte contract.

## 3. Routing and errors

Evaluate the following stages in order. A failure ends processing, with no additional SQL except a required rollback.

1. Select the [response type](#representation-selection). Reject an unsupported `Accept` with 406 before dispatch.
2. Match the path, including a canonical ticket or watch ID if present. The literal `match` is a distinct watch route. Unknown paths give 404. Reject the wrong method for a known path with 405.
3. Authenticate every route except login. Check the coarse role in the route table before interpreting any body fields. Missing, malformed or rejected credentials give 401. The wrong role gives 403.
4. On POST and PUT, check `Content-Type` and validate the declared document before opening a transaction. Return 415 or 400 as specified above.
5. Apply sections 4 and 5. For watches, validate a filter before testing the capacity limit and leave the index unchanged on every error. For tickets, use the repository operations below. A tenant boundary looks like a missing resource. Check owner or assignee before the revision. Check the revision before state. Check operation uniqueness last.

| Method | Path | Caller | Body | Success |
| --- | --- | --- | --- | --- |
| POST | `/v1/session` | Public | `{"id":11,"key":"<key>"}` | 200 token |
| POST | `/v1/tickets` | Member | `{"id":42,"op":7,"priority":3,"title":"Late delivery"}` | 201 ticket |
| GET | `/v1/tickets/{id}` | Member or agent | Empty | 200 ticket |
| POST | `/v1/tickets/{id}/claim` | Agent | `{"op":8,"revision":1}` | 200 ticket |
| POST | `/v1/tickets/{id}/resolve` | Agent | `{"op":9,"revision":2}` | 200 ticket |
| POST | `/v1/tickets/{id}/reopen` | Member | `{"op":10,"revision":3}` | 200 ticket |
| GET | `/v1/summary` | Agent | Empty | 200 summary |
| PUT | `/v1/watches/{id}` | Agent | `{"priority":2,"state":"open"}` | 201 new rule or 200 replacement |
| GET | `/v1/watches/{id}` | Agent | Empty | 200 saved rule |
| DELETE | `/v1/watches/{id}` | Agent | Empty | 200 removed rule |
| POST | `/v1/watches/match` | Agent | `{"priority":4,"state":"open"}` | 200 matching IDs |

All error bodies have exactly one field, for example `{"error":"stale_revision"}`.

| Status and reason phrase | Error values |
| --- | --- |
| 200 OK, 201 Created | Success bodies only |
| 400 Bad Request | `invalid_body` |
| 401 Unauthorized | `unauthenticated` |
| 403 Forbidden | `forbidden` |
| 404 Not Found | `not_found` |
| 405 Method Not Allowed | `method_not_allowed` |
| 406 Not Acceptable | `not_acceptable` |
| 409 Conflict | `duplicate_ticket`, `stale_revision`, `invalid_state`, `duplicate_operation`, `watch_limit` |
| 415 Unsupported Media Type | `unsupported_media` |
| 500 Internal Server Error | `storage_error` for unexpected database failures |

## 4. Authentication and authorization

H2 contains members 11 and 12 and agents 13 and 14 in tenant 1. Member 21 and agent 23 belong to tenant 2. Authenticate a login with one parameterized lookup by ID. Compare the stored lowercase hex proof with HMAC-SHA-256 of the supplied API key under the second launch key. Use a comparison that examines every byte for equal-length secrets. An unknown ID and a bad credential have the same response. Never put the proof or the API key in a token.

On success issue `{"token":"<JWT>"}`. Use the compact JWS representation in [RFC 7515](https://www.rfc-editor.org/rfc/rfc7515.html) and the [HS256 algorithm](https://www.rfc-editor.org/rfc/rfc7518.html#section-3.2). Encode each segment as unpadded base64url. The signing input is the first two encoded segments separated by a period. Sign its ASCII bytes with the first launch key. Use this exact header.

```json
{"alg":"HS256","typ":"JWT"}
```

This example payload identifies member 11 in tenant 1.

```json
{"aud":"giga","exp":1700003600,"iat":1700000000,"iss":"desk","role":"member","sub":"11","tenant":1}
```

Each protected request must carry `Authorization: Bearer <JWT>`. Verify exactly three nonempty canonical segments, the exact header, the full 32-byte MAC with a fixed-work comparison, and the complete payload shape. Pin HS256 independently of the untrusted header. Require `iss=desk`, `aud=giga`, a member or agent role, a canonical positive decimal subject string and a positive integer tenant, both in 1 through 999999. The timestamp fields are ten decimal digits. Require `iat <= now < exp` and `exp - iat = 3600`. Use the verified claims on every request. Do not query the account table again. See [JWT best current practices](https://www.rfc-editor.org/rfc/rfc8725.html#section-3).

## 5. Domain model and transactions

### Ticket lifecycle

A ticket is scoped by `(tenant,id)`. An agent can read any ticket in its tenant. A member can read or reopen only its own. GET issues one ticket lookup. Summary issues one aggregate query scoped to the caller's tenant. The reply contains all three counts including zeros. The ticket lookup returns one object, as in this example.

```json
{"agent":0,"id":42,"owner":11,"priority":3,"revision":1,"state":"open","title":"Late delivery"}
```

The summary for a tenant with only that ticket looks like this.

```json
{"claimed":0,"open":1,"resolved":0}
```

Each valid mutation begins a transaction. Creation inserts an open ticket with the caller as owner, agent 0 and revision 1. A duplicate primary key gives `duplicate_ticket`. A transition loads the tenant-scoped ticket, checks access, requested revision and phase, then increments the revision by one and updates the row using the old revision as a condition. An unmatched conditional update gives `stale_revision`.

| Command | Required state | Additional access check | New state and assignee |
| --- | --- | --- | --- |
| claim | open | None | claimed, acting agent |
| resolve | claimed | A nonzero assignee must be the acting agent | resolved, retain assignee |
| reopen | resolved | Acting member is the owner | open, agent 0 |

An illegal transition gives `invalid_state`. Each mutation must insert one audit event **after** writing the ticket, in the same transaction. The event stores the tenant, client operation ID, ticket ID, actor, resulting state and revision. Reusing an operation ID within the tenant gives `duplicate_operation`. Roll back the preceding ticket write, including a newly inserted ticket. Every failed mutation rolls back an open transaction. Commit exactly once on success, then return the new ticket. No business decision belongs in the JDBC process.

### Watch lifecycle

Each accepted socket starts with an empty index. The watch service keys a rule by **(verified tenant, verified subject, watch ID)** inside that index. The same key on a different socket names a different rule. Validate the token and the agent role on every call, even on an already authenticated connection. Another agent's rule is invisible to GET, DELETE and match. Their own PUT of the same ID creates a separate entry if space permits. Calls never consult H2 or mutate ticket data.

The filter for PUT and the incoming event description for POST have the same shape. Priority is an integer from 1 through 5. State is exactly `"open"`, `"claimed"` or `"resolved"`. The body must contain both fields in this order.

```json
{"priority":2,"state":"open"}
```

1. **PUT** stores one rule. If the key exists, replace the entire value and return 200 even if the value is unchanged. Otherwise return 201 after insertion. The [configured limit](#packaged-configuration) applies across all identities on the connection. In the reference build it allows four rules. A fifth distinct key returns 409 with `watch_limit`. Replacement is still legal at capacity.
2. **GET** returns the stored rule without modifying it. A missing key returns 404 with `not_found`.
3. **DELETE** returns the removed rule and releases one slot. A second deletion returns 404 with `not_found`.
4. **POST match** considers every rule owned by the caller on this connection. Include an ID once if the state equals the event state and the rule's minimum priority is less than or equal to the event priority. Sort IDs as ascending integers. Return an empty `ids` list when there are no matches. The event is supplied by the request, independent of the order in which ticket transactions complete. Matching does not consume subscriptions or send outbound notifications.

For example, consider the following requests under the same valid token on one connection. All keys refer to this agent unless another caller is stated. Responses to PUT, GET and DELETE use the exact field order shown.

| Request | Body | Status and response |
| --- | --- | --- |
| `PUT /v1/watches/10` | `{"priority":4,"state":"open"}` | 201 `{"id":10,"priority":4,"state":"open"}` |
| `PUT /v1/watches/9` | `{"priority":2,"state":"open"}` | 201 `{"id":9,"priority":2,"state":"open"}` |
| `POST /v1/watches/match` | `{"priority":3,"state":"open"}` | 200 `{"ids":[9]}` |
| `POST /v1/watches/match` | `{"priority":4,"state":"open"}` | 200 `{"ids":[9,10]}` |
| `GET /v1/watches/9` as a different agent | Empty | 404 `{"error":"not_found"}` |
| `PUT /v1/watches/10` | `{"priority":1,"state":"claimed"}` | 200 `{"id":10,"priority":1,"state":"claimed"}` |
| `DELETE /v1/watches/9` | Empty | 200 `{"id":9,"priority":2,"state":"open"}` |
| `POST /v1/watches/match` | `{"priority":5,"state":"open"}` | 200 `{"ids":[]}` |

## 6. H2 and the JDBC channel

The driver loads H2 2.4.240 after verifying the [driver digest](../../../../cmake/StageComparison.cmake). It owns a private [in-memory H2 database](https://h2database.com/html/features.html#in_memory_databases) and loads [schema.sql](schema.sql). All six repositories, including Java, send SQL through the same local pipe to [H2Host](../../drivers/giga/H2Host.java). This keeps the JDBC boundary identical and avoids a second network service. The bridge prepares all six statements from the [SQL contract](../../drivers/giga/statements.sql) once before any application starts. It binds values and returns a single row or update count. The applications own the SQL and transaction boundaries.

One ASCII command line ends with LF. Windows text streams may add a CR immediately before that LF. Send `BEGIN`, `COMMIT`, `ROLLBACK` or an SQL statement with positional `?` markers. Append a tab before each parameter. Prefix an integer with `i` and text with `s`. For example `SELECT tenant,kind,proof FROM accounts WHERE id=?<TAB>i11`. No value can contain a tab or newline. Flush and read exactly one LF-terminated reply. Values in a `ROW` reply are tab-separated without type prefixes.

| Reply | Meaning |
| --- | --- |
| `OK` | Completed transaction command or exactly one affected row |
| `ROW<TAB>...` | One result row in projection order |
| `NONE` | No rows or zero affected rows |
| `DUP` | H2 unique constraint violation, SQLState 23505 |
| `FAIL` | Unexpected storage or protocol error |

The six statements in [statements.sql](../../drivers/giga/statements.sql) are normative. Send the exact text of one statement without its terminating semicolon or surrounding whitespace. The host rejects any other text. Bind arguments left to right with the types shown below. Only title and phase are text. All other parameters are integers.

| Statement in file order | Bound parameters | Result |
| --- | --- | --- |
| Account | account ID | tenant, role, proof or no row |
| Ticket | tenant, ticket ID | owner, agent, priority, title, phase, revision or no row |
| Create | tenant, ticket ID, owner, agent, priority, title, phase, revision | One insert or duplicate |
| Transition | agent, phase, new revision, tenant, ticket ID, previous revision | One update or zero rows |
| Audit | tenant, operation ID, ticket ID, actor, resulting phase, new revision | One insert or duplicate |
| Summary | tenant | claimed, open and resolved counts |

Use no extra reads, batches, retries, stored procedures or other persistence. The driver verifies query, update, conflict and transaction counts and all persisted ticket and event values after every replay.

### Audit protocol

The host opens one private JDBC connection per case and size. It inserts the six accounts before any application starts. Between replays, with no request outstanding, the runner sends `!RESET` and waits for acknowledgement. The host checks that no transaction remains open, clears events before tickets and starts a fresh trace. The host records one symbol for each application command in execution order.

| Symbol | Operation |
| --- | --- |
| `b`, `c`, `r` | Begin, commit and rollback |
| `q` | A query returning one row or no row |
| `w`, `z` | A write affecting one row or no row |
| `d` | Unique constraint violation |
| `!` | Storage failure |

After a replay, `!AUDIT` returns the lowercase SHA-256 of all persisted rows followed by the trace. Each row begins with a single character, then a tab before each value and one LF at the end. Use ASCII, ordinary decimal integers and unchanged text. Use these projections and numeric orderings in sequence.

| Prefix | Fields | Order |
| --- | --- | --- |
| `A` | id, tenant, kind, proof | id |
| `T` | tenant, id, owner_id, agent, priority, title, phase, revision | tenant, id |
| `E` | tenant, op, ticket, actor, phase, revision | tenant, op |

For example, the trace of a successful transition is `bqwwc`. A successful update followed by a duplicate audit event is `bqwdr`. The two traces are distinguishable even if a later request overwrites a ticket. The host's own setup, checks and teardown never enter the trace.

## 7. Dataset and conformance

A small input has one 64-step ticket episode. Standard has eight consecutive episodes in one database. In `live_desk` each episode adds 64 watch steps on the other connection. The selected seed determines the credentials and token signatures. Ticket and watch scenarios come from the reference transcript. The independent [dataset builder and reference transcript](../../fixtures/README.md) produce exact requests, replies and the expected H2 snapshot. Every language sees the same requests, including valid login tokens, expired and invalid credentials, forbidden actions, invalid bodies, cross-tenant reads, conflicts and retries. The driver never supplies the expected result to a service.

The exported [dataset](README.md#run-it) is the authoritative wire fixture for its seed. Version `hapanta.giga.desk.v3` contains the public clock, keys, accounts, conformance replay and selected datasets. If any selection includes `live_desk`, the file also contains the `connectionIsolation` and `duringHeldInsert` sequences described below. Each dataset has a `case`, a `size`, the active client count in `clients`, the three SHA-256 digests, the complete SQL trace and an ordered `exchanges` array. Each exchange has `step`, `sqlTrace`, `request` and `response` strings. An optional `client` selects `tickets` (the first socket, also the default) or `watches` (the second socket). Each step's `sqlTrace` gives the expected command outcomes for that exchange. Concatenation gives the replay's `sqlTrace`. Decode the outer JSON once. Send only the request string's ASCII bytes. The expected responses use the canonical envelope. The driver compares successful login tokens before subsequent requests use their predetermined copies, so one implementation cannot change the inputs for another.

### Representation schedule

Generate each client's timed stream separately before interleaving. Let `i` be the zero-based index of that client's request across the whole replay. Let `e = floor(i / 64)`, and let `offset` be 0 for tickets and 1 for watches. Set `slot = (i + e + offset) mod 4`.

| Slot | Body for a normal POST or PUT | `Accept` |
| ---: | --- | --- |
| 0 | JSON | `application/json` |
| 1 | XML | `application/xml` |
| 2 | JSON | `application/xml` |
| 3 | XML | `application/json` |

For GET and DELETE ignore the input column and retain the output choice. The deliberately unsupported `text/plain` inputs keep that content type. Preserve malformed, escaped or spaced JSON test documents verbatim. Convert other JSON bodies in XML slots field by field, preserving even deliberately invalid scalar ranges, duplicate keys and field order. The [fixture builder](../../fixtures/README.md) defines those transformations independently of all six servers.

Write header fields in the order Host, Authorization if present, Content-Type if present, Accept and Content-Length. Spell Authorization as `authorization` for `i mod 3 = 1` and Accept as `accept` for `i mod 3 = 2`. Other occurrences use the capitalization above. Recalculate both lengths after encoding. These rules preserve the exact ticket bytes across sequential and concurrent runs.

The following counts include successes and errors. A pair of numbers gives JSON replies first and XML replies second. The totals cover one replay for all clients combined. The [wire tests](../../fixtures/README.md) pin the request and response digests for seed 517.

| Case | Size | JSON input | XML input | No body | Plain text | Total replies |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `tickets` | Small | 14 / 8 | 7 / 8 | 11 / 15 | 0 / 1 | 32 / 32 |
| `tickets` | Standard | 76 / 76 | 72 / 72 | 104 / 104 | 4 / 4 | 256 / 256 |
| `live_desk` | Small | 23 / 17 | 16 / 16 | 24 / 29 | 1 / 2 | 64 / 64 |
| `live_desk` | Standard | 146 / 146 | 142 / 142 | 212 / 212 | 12 / 12 | 512 / 512 |

### Ticket episode

The [generator](../../fixtures/README.md) derives keys by taking the lowercase hexadecimal SHA-256 of `giga/desk/v1/{seed}/{label}`. Labels are `jwt`, `login` and `member/{id}` for all six credentials. The [episode script](../../fixtures/README.md) reserves a different range of 10,000 IDs and operations per episode. The small ticket stream is the first 64 ticket exchanges of the standard stream for the same seed. Queue counts span all earlier episodes of that replay.

| Requests within each episode, one-based | Behavior under test |
| --- | --- |
| 1 through 9 | Six successful logins, bad key, unknown account and incomplete body |
| 10 through 18 | Absent or incorrect scheme, malformed token, altered signature, expiry, issue time, audience, issuer and algorithm |
| 19 through 24 | Role, path, method, media type, field range and document failures |
| 25 through 36 | Creation, key collision, owner and tenant visibility, claim preconditions and assignee enforcement |
| 37 through 45 | Conflicting event after update, read after rollback, retry, reopen and a second tenant |
| 46 through 56 | Aggregation, assignment, resolution and conflicting event after insert followed by a missing read |
| 57 through 64 | Cross-tenant transition, same ID in both tenants, invalid revision, path, lifetime and duplicate body field |

Per episode, expect 24 responses with 200, four with 201, five with 400, twelve with 401, five with 403, six with 404, one with 405, six with 409 and one with 415. Expect 37 queries, 28 successful writes, three duplicate writes, 22 begins, 13 commits and nine rollbacks. Each episode leaves four additional tickets and 13 additional events.

### Watch episode

The [watch transcript](../../fixtures/README.md) has its own sequence of exchanges. It cannot change ticket inputs. Choose one agent in tenant 1. Begin with eight failures in order.

| Watch step | Failure | Status |
| ---: | --- | ---: |
| 1 | ID `01` | 404 |
| 2 | POST to a numeric watch path | 405 |
| 3 | Missing bearer token | 401 |
| 4 | Member token with the wrong media type | 403 |
| 5 | Agent token with the wrong media type | 415 |
| 6 | Priority zero | 400 |
| 7 | Unknown event state | 400 |
| 8 | Duplicate priority field | 400 |

Steps 9 through 64 consist of four 14-step sessions. In each session choose a state `s`, its successor `t` in the cycle open, claimed, resolved, and adjacent numeric IDs `k` and `k+1`. The guest is the other agent in the same tenant in sessions 1 and 3 and agent 23 in sessions 2 and 4.

| Session steps | Requests and expected effects |
| --- | --- |
| 1–4 | Match priority 5 in state `s` against the empty index. Install `k+1` at priority 4 and `k` at priority 2 in state `s`. Read `k+1`. |
| 5–6 | Match priorities 3 and 4 in `s`. The replies contain `[k]` and `[k,k+1]` respectively. |
| 7–9 | The guest fails to read `k`, then creates its own `k` at priority 3 in `t`. The original agent replaces `k+1` with priority 2 in `t`. |
| 10–12 | Match priority 5 in `s` to obtain only `k`. Delete it and confirm a missing read. |
| 13–14 | Delete the agent's `k+1`, then the guest's `k`. The connection is empty again. |

Each watch episode produces 36 responses with 200, twelve with 201, three with 400, one with 401, one with 403, nine with 404, one with 405 and one with 415. There are no SQL commands. Watches must reach the empty state through these requests. There is no watch reset between replays.

### Untimed checks

Before each server's first replay, send 53 conformance requests using the same fixture keys. The driver sends each request in three writes split after byte five and before the last byte. TCP may combine these writes. `!RESET<TAB>3` tells the host to fail only SQL operation three of this replay. A ticket insert succeeds, the event write returns `FAIL`, and the service must issue rollback and return 500. Check a missing ticket, an empty queue, and success of the *same* create after restoration. The [first 33 checks](../../fixtures/README.md) also cover the last valid token second, signed malformed claims, validation precedence and document boundaries.

The [last 20 checks](../../fixtures/README.md) exercise representation selection independently of the timed schedule.

| Checks | Required outcome |
| --- | --- |
| 34–37 | Send the same XML login with no `Accept`, `*/*`, JSON and XML. Expect the same token in three JSON replies and one XML reply. |
| 38–40 | Reject an otherwise valid ticket create and watch PUT with `Accept: text/plain` as 406. Both replies are JSON. An XML GET confirms that the watch is absent. Neither write may reach storage. |
| 41–43 | An unsupported input type returns 415 in XML. A JSON declaration with an XML body returns 400 in XML. An XML declaration with a JSON body returns 400 in JSON. |
| 44–53 | Reject ten invalid XML match documents with 400 in XML. Cover truncation, trailing space, reordered, duplicate or extra fields, a leading zero, a character reference, CDATA, a namespace and a DTD. |

Validate the trace and table digest. A normal reset disables the injected failure.

For `live_desk`, perform these extra steps around the same 53 requests. The driver owns the control messages. The application's standard output remains reserved for its SQL commands.

1. Use `!RESET<TAB>3<TAB>HOLD` instead of the ordinary fault reset. Issue the first `connectionIsolation` request on the ticket socket. Agent 13 creates rule 999999 for resolved events at priority 5.
2. Start the first ticket request. H2 executes `BEGIN` and a successful ticket insert. The host checks for the exact trace `bw` with auto-commit disabled, writes `HELD` to the runner on standard error and withholds the insert acknowledgement. The ticket handler must still be waiting.
3. On the other socket, complete all 16 `duringHeldInsert` exchanges, validating each complete response before the next request. Agent 13 installs IDs 999999, 10, 9 and 1. A fifth rule fails with `watch_limit`. Replacement of ID 1 succeeds. A match for open events returns `[9,10,999999]`. A different tenant sees no matches. Agent 14 cannot remove ID 1. A read, four deletes, a repeated delete and an empty match finish the check. A single shared index would produce an incorrect first status or overwrite the original rule.
4. Only after these replies, send `!RELEASE`. The host acknowledges the runner and sends the held `OK` to the application. The event command fails as scheduled. Require the exact trace prefix `bw!r` and HTTP 500, then finish the other 52 checks.
5. On the ticket socket, run the remaining two `connectionIsolation` requests. Read and remove the original resolved rule. Audit the database and trace. No watch step can issue SQL. Abort on a stuck handler, incorrect reply, missing barrier or leaked transaction.

The barrier uses actual H2 execution and two sockets to prove progress without a machine-specific latency threshold. It applies only before timing. A failed check releases the host for cleanup and invalidates the run.

## 8. Replay and measurement

The runner uses one active language at a time on the same logical CPU. Each process, its active sockets and its JDBC session stay alive through verification, warm-up, calibration and timing. Before each replay, reset H2. Afterward, audit all tables and the trace. Any mismatch or timeout aborts publication. Use the same balanced six-language order, CPU affinity, warm-up floors, memory samples and ISA policy as the [other suites](../../README.md#measurement-protocol). Java completes at least 64 calls and the configured warm-up duration, followed by three calibration batches, before any measured round.

### Connection maintenance

One application can be idle while another completes a long warm-up. A single runner controls all traffic. Before sending the first measured byte of a replay, after the database reset, check a monotonic ten-second maintenance deadline. Long replays also check this deadline every 16 completed exchanges, after checking the last response and before reading the next start counter. If due, send the exported `keepAlive` exchange to every active socket, validate all replies, and advance the deadline by ten seconds from that check. The request is an unauthenticated `GET /v1/summary` and must return the canonical 401 challenge. It must leave the SQL trace and both subscription indexes unchanged.

Each application receives the same count of maintenance requests per active socket. A server joining after a maintenance cycle catches up before its first replay. Record the count in `KeepAlives` in the trial, omitted when zero. These requests are never emitted by a background timer. They cannot overlap a measured request or change the dataset, sample interval count, byte digests or throughput numerator.

### Request schedule

- **Sequential**. Read the Windows performance counter immediately before sending a ticket request. Read it again after framing the complete reply. Verify the response before beginning the next exchange.
- **Concurrent**. Take adjacent exchanges in ticket, watch order. On odd-numbered pairs send the ticket first. On even-numbered pairs send the watch first. Read the common start counter before the first send. Write both requests to their respective sockets before reading either response. Two readers record the complete frames and independent stop counters. Wait for both, then verify both and advance to the next pair. There is no sleep, retry or speculative next request.
- **Scope**. Time loopback I/O, request parsing, authorization, controller and service work, any SQL and H2 work, response serialization, framing and client scheduling through receipt. Exclude fixture generation, process and JVM startup, connection establishment, conformance, H2 reset, answer comparison and final audit. A pair may finish in either order. The schedule and the barrier test concurrent progress on one CPU. They do not measure multicore scaling.

### Recorded values

`Hz` is the positive frequency returned by `QueryPerformanceFrequency`. A timed sample holds exactly `Calls × N` positive `RequestTicks` in dataset order. The following equations use zero-based indices. Each entry measures its own completion relative to its request or pair start.

```text
tickets   Ticks = sum(RequestTicks[i])
live_desk Ticks = sum(max(RequestTicks[2*j], RequestTicks[2*j+1]))
seconds per replay = Ticks / Hz / Calls
requests per second = N / median(seconds per replay)
```

For example, four consecutive completion intervals of 80, 45, 50 and 65 ticks give two elapsed pair durations of 80 and 65 ticks. Their contribution is 145 ticks. All four values contribute to the latency percentiles. The concurrent report also requires `OverlapChecks = 16` per trial, recorded only once all six applications pass the held-insert checks.

Compute P50, P95 and P99 over the individual intervals pooled across that series’ measured rounds. For the per-controller chart, repeat this calculation for even-indexed ticket completions and odd-indexed watch completions separately. The aggregate rate counts both requests in each pair. The rate for either controller is half that value. Interpolate between adjacent sorted values at zero-based index `p × (count - 1)`. Retain fast errors, slow writes and all measured rounds. Count the application executable or complete uncompressed Java archive, including its packaged configuration, separately from the common H2 host, JDBC driver and installed runtimes. Record the SHA-256 of the shared properties bytes as `Giga.ResourceSHA256`.

### Operation breakdown

For the sequential case, an empty SQL trace and 401 is a JWT rejection. Other empty traces are early errors. A single query is a login, ticket read or queue summary according to the route. A trace ending in `c` is a committed create, claim, resolve or reopen. A trace ending in `r` is a rollback.

For the concurrent case, classify by client first. Group ticket requests into login, early errors including JWT rejections, reads including summaries, commits and rollbacks. The eight invalid watch requests form the watch rejection group. Classify the remaining watch operations as PUT, GET including hidden or deleted rules, DELETE or match. Report each group's count per replay and median latency across all measured replays. The groups partition the input. Their medians need not sum to the median replay time.

### Format breakdown

For each profile and size, group the same measured intervals by the pair of request and response `Content-Type` values. Keep a separate group for requests without a body and another for the deliberate `text/plain` inputs. Use each group's count per replay and its median over all measured rounds, including failures. Omit empty rows. The [representation schedule](#representation-schedule) gives the expected counts.

The format and operation tables are two views of the same observations. In the live profile both include the overlap with the other client. Different combinations can have different distributions of operations, SQL costs and document sizes. These tables measure a complete service under the specified traffic mix. They cannot isolate the cost of a codec.
