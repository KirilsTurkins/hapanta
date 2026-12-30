# Enterprise identity management with SCIM

[Library](../../README.md) · [Guides](../README.md) · [std.scim](../../modules.md#scim) · [Directory packages](../../packages.md#directory)

The [SCIM core schemas](https://www.rfc-editor.org/rfc/rfc7643.html) describe users and groups. The [SCIM protocol](https://www.rfc-editor.org/rfc/rfc7644.html) defines how to change and query them. `std.scim` works with UTF-8 bytes and the [JSON cursors](../formats/interchange.md) used throughout the library. It makes no network requests and retains no shared state.

[Directory operations](../../../../library/packages/directory/scim/core) · [Resources](../../../../library/packages/directory/scim/resources) · [Query evaluation](../../../../library/packages/directory/scim/query) · [Events](../../../../library/packages/directory/scim/events)

The [schema and event identifiers](../../../../library/packages/directory/scim/resources/identifiers.hap) are shared by the resource, query and event packages. [Field operations](../../../../library/packages/directory/scim/resources/fields.hap) apply SCIM name matching, while [JSON fragments](../../../../library/packages/directory/scim/resources/fragments.hap) retain the original value bytes when editing a different attribute.

## Provision a user

`Parse` reads a User or Group and returns a `parsed` cursor. It checks attribute types, required names, case-insensitive duplicates, primary flags and the Enterprise User extension. Other declared extension objects are retained without schema-specific validation. `Write` produces response bytes and removes the write-only password. Treat raw input and intermediate cursors as confidential.

```hapanta
"Provision an account and update its department" ⊨
    schema ← "urn:ietf:params:scim:schemas:core:2.0:User"
    body ← std.formats.json.Encode ⟨schemas: [schema], userName: "alex", active: true⟩
    ⟨parsed: user⟩ ↞ std.scim.Parse body
    ⟨parsed: saved⟩ ↞ ⟨id: "a1"⟩ std.scim.Create user
    path ← "urn:ietf:params:scim:schemas:extension:enterprise:2.0:User:department"
    patch ← std.formats.json.Encode ⟨schemas: ["urn:ietf:params:scim:api:messages:2.0:PatchOp"], operations: [⟨op: "add", path: path, value: "Sales"⟩]⟩
    ⟨parsed: updated⟩ ↞ saved std.scim.Patch patch
    ⟨filter: sales⟩ ↞ std.scim.Filter path , " eq \"sales\""
    sales std.scim.Matches updated
```

`Create` takes a provider-assigned `id` and optional `meta` on the left. `current std.scim.Replace incoming` replaces writable values and retains server-managed fields. `Patch` takes an existing cursor and a PatchOp byte vector. It applies operations in order and returns a changed cursor only after validation. For example, removing `members[value eq "a1"]` affects only matching group entries. Selecting a primary entry clears the previous primary. Invalid operations return an `error` such as `invalidPath`, `mutability` or `noTarget`.

### Manage a collection

Use `resources std.scim.Apply request` with a vector of parsed resources for one tenant. For an empty directory take zero elements from a vector of JSON cursors. The request has a `method`, a relative `path` and, for writes, a UTF-8 `body`. A POST also needs the new server-assigned `id` as decoded text. Use the returned `location` for subsequent requests. Each path component is decoded once. An encoded slash or dot segment is rejected. PUT and PATCH accept an optional new `version`. Supply `ifMatch` to check the stored version before writing.

```hapanta
"Create a group and retrieve its assigned identifier" ⊨
    empty ← 0 ↑ [(std.formats.json.Parse b"{}").parsed]
    schema ← "urn:ietf:params:scim:schemas:core:2.0:Group"
    body ← std.formats.json.Encode ⟨schemas: [schema], displayName: "Sales"⟩
    ⟨result: created⟩ ↞ empty std.scim.Apply ⟨method: "POST", path: "/Groups", id: "g1", body: body⟩
    created.status = 201
    ⟨result: fetched⟩ ↞ created.resources std.scim.Apply ⟨method: "GET", path: "/Groups/g1"⟩
    fetched.body ≡ created.body
```

The `result` includes the updated `resources`, HTTP `status`, response `body`, `location` and `version`. Apply checks IDs and folded usernames for uniqueness, derives direct memberships from groups and removes dangling membership links on DELETE. It supports POST on collections and GET, PUT, PATCH and DELETE on individual resources. Use Search for collection reads. Derived membership changes invalidate the old version. Assign a fresh one before publishing a versioned resource. The application authenticates callers, enforces permissions, assigns stable IDs and versions, and commits successful changes atomically. Handle password updates separately before discarding input. The in-memory directory does not store credentials.

`Bulk` validates a BulkRequest and returns its operation cursors and `failOnErrors`. For execution use `resources std.scim.RunBulk ⟨bytes: body, ids: ids⟩`. Supply one ID per POST in original request order. The executor resolves temporary identifiers, including forward references, and returns a BulkResponse in request order along with the updated collection and failure count. Failed dependencies produce status 424. Earlier successful changes survive later errors. `BulkResponse` also encodes a vector of operation-result cursors from an external provider.

## Search and pagination

`Filter` compiles presence, equality, ordering, substring, prefix and suffix comparisons, Boolean combinations, grouping and value paths. In `emails[type eq "work" and value ew "@example.org"]`, both predicates must match the same email. `Matches` accepts a compiled filter and a cursor. Comparisons fold and normalize text unless the field is case-exact. Ordering of timestamps uses the calendar library's instant range.

`options std.scim.Search resources` accepts an authorized vector and a `query` cursor with search attributes. Set `startIndex` for one-based index paging or `cursor` for [cursor paging](https://www.rfc-editor.org/rfc/rfc9865.html). A zero count returns only the total. Negative counts select the same response for index paging and return `invalidCount` for cursor paging. Use `sortBy` and `sortOrder` for stable ordering. Multi-valued attributes sort by the primary entry, falling back to the first. Select fields with either `attributes` or `excludedAttributes`. Core passwords are omitted even when requested. Filter custom extensions according to the caller’s permissions before searching.

```hapanta
"Continue a search using a server-side cursor" ⊨
    schema ← "urn:ietf:params:scim:schemas:core:2.0:User"
    User name ← (std.scim.Parse std.formats.json.Encode ⟨schemas: [schema], userName: name⟩).parsed
    users ← User¨ "alice"‿"bob"
    query ← (std.formats.json.Parse std.formats.json.Encode ⟨cursor: "", count: 1, sortBy: "userName"⟩).parsed
    options ← ⟨endpoint: "/Users", scope: "tenant-1:reader:v1", query: query, nextCursor: "example-handle", now: 50⟩
    ⟨page: first⟩ ↞ options std.scim.Search users
    ⟨query: next⟩ ↞ query std.scim.Next first.bytes
    resume ← options ∪ ⟨prior: first.continuation, query: next, now: 51⟩
    ⟨page: last⟩ ↞ resume std.scim.Search users
    (next std.scim.Next last.bytes) ≡ ⟨done: ⟨⟩⟩
```

Generate a fresh unpredictable URL-safe `nextCursor` for each non-final page. The fixed handle above is for the test only. Store `continuation` privately under that handle. Look it up on the server and pass it as `prior`. Bind `scope` to the tenant, caller and permission revision. Check authorization again on every page and supply the same ordered snapshot, omitting resources the caller can no longer read. Changing scope or endpoint invalidates the cursor. Preserve query member order and representation when resuming. `Next` copies the query and updates just its cursor. `now` and `cursorTimeout` use seconds.

## Protocol integration

- `Schema` describes User, Group and EnterpriseUser attributes. `ResourceType` describes User or Group. `Config` takes an `authenticationSchemes` vector and optional `etag`, `events`, `asyncRequest` and pagination settings. The paging defaults are index, 100 items per page, a maximum of 1,000 and a timeout of 300 seconds. Pass matching settings to Search.
- `Request` prepares a method, relative target, headers and body. It accepts a vector of query name/value pairs and optional `ifMatch`, `async` and `wait` fields. Supply the trusted service root, authorization and HTTPS transport separately.
- `Error` takes a numeric HTTP status, detail text and an optional `scimType`. Send its bytes with the matching status and SCIM JSON media type.

Input limits are 1 MiB, 32 JSON levels, 50,000 items and 128 numeric digits. PATCH accepts up to 256 operations, bulk up to 1,000. Filters are bounded to 8,192 bytes, 512 tokens and 32 tree levels. Adjacent runs of `and` and `or` are balanced during compilation.

## Security events

[SCIM Security Event Tokens](https://www.rfc-editor.org/rfc/rfc9967.html) use a top-level SCIM subject identifier. `std.scim.events.Event` converts `subject` into `sub_id` and constructs the event URI from a type such as `feed:add`, `prov:patch:notice` or `misc:asyncresp`. The payload is a JSON cursor. Full provisioning events carry `data`, notices carry `attributes` and lifecycle events use an empty object.

```hapanta
"Check a signed provisioning notice for the intended receiver" ⊨
    key ← ⟨alg: "HS256", key: b"01234567890123456789012345678901"⟩
    claims ← ⟨iss: "https://id.example", aud: "sync", iat: 100, jti: "e1", txn: "t1", subject: ⟨uri: "/Users/a1"⟩⟩
    payload ← (std.formats.json.Parse std.formats.json.Encode ⟨attributes: ["active"]⟩).parsed
    ⟨bytes: bytes⟩ ↞ claims std.scim.events.Event ⟨type: "prov:patch:notice", payload: payload⟩
    ⟨token: token⟩ ↞ key std.scim.events.Issue bytes
    policy ← ⟨key: key, issuer: claims.iss, audience: "sync", now: 105, maxAge: 60, seen: 0 ↑ [""]⟩
    ⟨verified: event⟩ ↞ policy std.scim.events.Verify token
    event.uri ≡ "/Users/a1"
```

Use a dedicated [signing key](../security/authorization.md), never the test key. The signed profile pins `secevent+jwt`, requires an audience and rejects `sub` and `exp`. Verification checks issuer, audience, issued time, maximum age, optional leeway of up to 120 seconds, and previously seen token IDs. Atomically record each accepted issuer and ID in durable replay storage alongside the processed change. The caller manages delivery, confidentiality and key rotation.

For asynchronous POST, PUT, PATCH or DELETE requests, use `Accepted` with a `txn` and `location` for the empty 202 response. Supply a rooted path or HTTPS URL with no credentials or fragment. Require authorization at the result endpoint. Avoid surrounding whitespace in `txn` so the header matches the signed claim. Supply the same `txn` to Verify for completion. For bulk requests, `txn std.scim.events.Transaction index` derives the correlation value from the zero-based operation index. Retain the transaction ID separately from the token's unique ID.
