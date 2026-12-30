# Advanced WebDAV

[Library](../../README.md) · [Guides](../README.md) · [std.dav](../../modules.md#dav) · [Web packages](../../packages.md#web)

Build requests with an HTTP `authority`, a request `target` and optional extra `fields` containing name and value pairs. Builders return `bytes` for the caller's HTTP transport. Inspect the result tag before using it. Malformed input can return `invalid`, an unsupported state change can return `precondition`, and XML and URI errors propagate. The examples below use known valid inputs.

[HTTP and WebDAV](http.md) · [Contacts and calendars](../formats/contacts.md) · [DAV source](../../../../library/packages/web/dav/core)

Use a bare local name for DAV properties and privileges. Write names in other namespaces as `{urn:example}rating`. Pass resource references as absolute paths or absolute URIs. The caller handles authentication, canonical principal URLs, persistence and concurrent updates.

## Discover a service and evaluate conditions

Use `std.dav.discovery.Lookup` to build the DNS query. Pass the decoded answers to `Resolve` and supply an independent nonnegative draw for equal priorities. The [SRV selection rule](https://www.rfc-editor.org/rfc/rfc2782.html) includes both zero and the total weight. A sole dot target returns `unavailable`. With no SRV answer, discovery keeps the original domain and ignores the TXT path.

```hapanta
"Discover a service and read a conditional request" ⊨
    q ← ⟨service: "caldav", domain: "example.org"⟩
    server ← ⟨priority: 1, weight: 5, port: 8443, target: "office.example.org."⟩
    found ← std.dav.discovery.Resolve q ∪ ⟨srv: [server], txt: ["path=/calendar/"]⟩
    "https://office.example.org:8443/calendar/" ≡ found.endpoint.url
    result ← std.dav.If "(<urn:lock:test> [\"v1\"]) (Not <urn:lock:other>)"
    2 = ≢ result.lists
    2 = ≢ (⊃ result.lists[0]).terms
```

An `If` field uses either resource tags throughout or no resource tags. Each list gives an alternative. All of its terms must hold together. [WebDAV multistatus responses](https://www.rfc-editor.org/rfc/rfc4918.html#section-13) must use one reference form with distinct resource URLs. A missing property with status 404 leaves the resource intact. Only a resource-level 404 can remove an item during synchronization.

## Access control

Use [RFC 3744](https://www.rfc-editor.org/rfc/rfc3744.html) access control entries in server order. Each entry has a `principal`, a boolean `grant` and a nonempty vector of `privileges`. For `href` or `property` include the URL or property name in `value`. Other principals are `all`, `authenticated`, `unauthenticated` and `self`. Set `invert` to match the complement.

```hapanta
"Check group membership and send just the editable entries" ⊨
    team ← ⟨principal: "href", value: "/groups/docs", grant: true, privileges: ["read"]⟩
    entries ← [⊂ team]
    request ← std.dav.acl.Set ⟨authority: "example.org", target: "/docs/", entries: entries⟩
    wire ← (std.http.v1.ParseRequest request.bytes).request
    "ACL" ≡ wire.method
    acl ← (std.dav.acl.Parse wire.body).entries
    acl std.dav.acl.Allows ⟨user: "/u/kim", groups: ["/groups/docs"], required: ["read"]⟩
    ¬ acl std.dav.acl.Allows ⟨required: ["read"]⟩
```

`Parse`, `Privileges` and `Restrictions` accept XML bytes or a property node from `std.dav.MultiStatus`. Pass trusted group memberships, `self` and resolved principal `properties` as name and value pairs to `Allows`. Each matching entry decides outstanding privileges in order. An undecided privilege fails the check. `Privileges` returns the current user's `privileges` or a supported privilege tree as `capabilities`. Include its `aggregates` in the decision input for server-specific privilege relationships. The decision compares individual privileges. A grant for every child can satisfy a request for the aggregate.

Merge the server's `capabilities` and `restrictions` into the specification for `Set` or `previous std.dav.acl.Replace spec`. Send only editable entries. Local replacement keeps protected and inherited entries, checks required principals and inserts replacements at the first editable slot. It checks conflicts for the same principal selector. The server remains authoritative for principal equivalence and policy.

Use `std.dav.acl.Report` with `kind` set to `acl-principal-prop-set`, `principal-match`, `principal-search-property-set` or `principal-property-search`. The latter takes a `search` vector of records with `properties` and `match`. Specify returned `properties` separately. `std.dav.acl.ParseReport` decodes a `principal-search-property-set` into `properties` with a name, description and language. The other three reports use `std.dav.MultiStatus`.

## Ordered collections and version history

For [RFC 3648](https://www.rfc-editor.org/rfc/rfc3648.html), keep each member as one encoded URI segment. `std.dav.order.Create` builds MKCOL with an ordering URI, defaulting to `DAV:custom`. Use `Position` and `ParsePosition` for individual header values. `Bind` appends a new member by default and preserves a replacement's position. `Unbind` removes one segment. `Patch` builds ORDERPATCH and `Parse` reads its XML body. Specify `first`, `last`, or a `relative` segment with `before` or `after`. `Apply` evaluates moves sequentially and publishes the collection only after all succeed.

```hapanta
"Version the order of collection members" ⊨
    original ← ⟨ordering: "DAV:custom", members: "draft"‿"index"⟩
    moves ← [⊂ ⟨segment: "index", place: "first"⟩]
    edited ← (original std.dav.order.Apply ⟨moves: moves⟩).collection
    "index"‿"draft" ≡ edited.members
    start ← (std.dav.version.Start ⟨version: "/v/1", snapshot: original⟩).state
    work ← (start std.dav.version.Apply ⟨method: "CHECKOUT"⟩).state
    next ← (work std.dav.version.Apply ⟨method: "CHECKIN", version: "/v/2", snapshot: edited⟩).state
    original ≡ (next std.dav.version.Apply ⟨method: "UPDATE", version: "/v/1"⟩).state.snapshot
```

For [DeltaV](https://www.rfc-editor.org/rfc/rfc3253.html), `std.dav.version.Request` builds a method-specific request. `Label` and `ParseLabel` handle UTF-8 header escaping. The LABEL method takes the original text.

| Method | Input |
| --- | --- |
| VERSION-CONTROL, BASELINE-CONTROL | Optional `version` or `baseline` URL respectively |
| CHECKOUT | Optional `activities` or `newActivity`, plus `forkOk`, `applyToVersion` and `unreserved` |
| CHECKIN | Optional `keepCheckedOut` and `forkOk` |
| UNCHECKOUT, MKWORKSPACE, MKACTIVITY | Request target |
| UPDATE | A `version` URL or a `label` |
| LABEL | A `label` and an `action` of `add`, `set` or `remove` |
| MERGE | Nonempty `sources`, optional `properties`, `noCheckout`, `noAutoMerge` and checkout options |

`std.dav.version.Report` accepts a `kind`. Use `std.dav.MultiStatus` for `version-tree`, `expand-property` and `locate-by-history`. Supply nested `expand` entries with `name` and optional `children` for expansion, or `histories` and `properties` for lookup. Use `std.dav.version.ParseReport` for `compare-baseline`, `merge-preview` and `latest-activity-version`. These requests take an `href`. DeltaV reports omit `Depth` by default. When requesting an explicit `depth`, read the enclosing multistatus first. The response contains ordered `report.changes` with `kind` and `hrefs`, or a single `version`.

`Start` and `Apply` model one resource. Save content, dead properties and any collection order together in the snapshot. CHECKIN takes a fresh version URL and an optional `fork` policy of `allow`, `discouraged` or `forbidden`. UNCHECKOUT restores the checked-in snapshot. UPDATE and the local single-source MERGE select by version or label. MERGE follows ancestry and returns a `conflict` on divergent versions. Supply a resolved `snapshot` to check out a merge with both predecessors. Workspace, activity and baseline operations build wire requests only.

## Collection synchronization and Prefer

Use the [shared sync workflow](../formats/contacts.md) for [RFC 6578](https://www.rfc-editor.org/rfc/rfc6578.html) collections. Send [RFC 8144](https://www.rfc-editor.org/rfc/rfc8144.html) preferences through `fields`. To reduce a response, pass the HTTP policy and the parsed multistatus to `std.dav.Reduce`. Include the exact root href when omitting the root. Keep the sync token separately.

```hapanta
"Retain deletion notices when suppressing missing properties" ⊨
    prefs ← (std.http.prefer.Parse "return=minimal").preferences
    policy ← prefs std.http.prefer.Dav ⟨method: "REPORT", status: 207⟩
    raw ← b"<multistatus xmlns='DAV:'><response><href>/old</href><status>HTTP/1.1 404 Gone</status></response></multistatus>"
    rows ← (policy std.dav.Reduce std.dav.MultiStatus raw).responses
    404 = (⊃ rows[0]).status
```

[Behavior cases](../../../../library/tests/cases/web/advanced-dav.hap) · [Field boundaries](../../../../compiler/tests/app/dav_fields_test.go) · [HTTP and XML integration](../../../../compiler/tests/app/advanced_dav_test.go) <!-- checkout -->
