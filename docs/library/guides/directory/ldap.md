# LDAP directory services

[Library](../../README.md) · [Guides](../README.md) · [std.ldap](../../modules.md#ldap) · [Directory packages](../../packages.md#directory)

LDAPv3 operations are grouped under `std.ldap`. [RFC 4510](https://www.rfc-editor.org/rfc/rfc4510) describes the specification family.

[LDAP sources](../../../../library/packages/directory/ldap) · [Names and filters](../../../../library/packages/directory/ldap/syntax) · [Message codec](../../../../library/packages/directory/ldap/protocol) · [Schema](../../../../library/packages/directory/ldap/schema) · [Client](../../../../library/packages/directory/ldap/client) · [URLs](../../../../library/packages/directory/ldap/url) · [LDIF](../../../../library/packages/directory/ldap/ldif)

The [public API cases](../../../../library/tests/cases/directory/ldap.hap) cover the wire and schema rules. The [byte and matching comparisons](../../../../compiler/tests/app/ldap_strings_test.go) check each octet, escape boundaries and whitespace handling. <!-- checkout -->

## Create and inspect a search

```hapanta
"Search for a literal asterisk" ⊨
    value ← std.ldap.filter.Escape b"Jo*"
    query ← ⟨id: 1, op: "search", dn: "dc=example", scope: "sub", filter: ("(cn=" , value , ")"), attributes: "cn"‿"sn"⟩
    bytes ← (std.ldap.Encode query).bytes
    packet ← (std.ldap.Decode bytes).packet
    query.filter ≡ packet.message.filter
    0 = ≢ packet.rest
```

Use `std.ldap.filter.Escape` on assertion octets and `std.ldap.dn.Escape` on individual naming values. The two use different escaping rules. Keep attribute names and filter operators under application control.

- [Distinguished names](https://www.rfc-editor.org/rfc/rfc4514) use `std.ldap.dn.Parse` and `Format`. The `dn` vector is leaf first. Each boxed RDN holds boxed assertions with `type`, `value` octets and a `ber` marker. The empty name denotes the root. `Parent` returns `formatted` or `absent`. `Unescape` returns raw `bytes`.
- [Filters](https://www.rfc-editor.org/rfc/rfc4515) use `std.ldap.filter.Parse` and `Format` for text and trees. `Encode` converts text to BER and `Decode` converts BER to a tree. Branches contain boxed `children`. Leaves have an `attribute` and binary `value`, substring `parts`, or a presence test. Extensible matches include `rule` and `dn`. Nesting is bounded at 64.
- [LDAP URLs](https://www.rfc-editor.org/rfc/rfc4516) use `std.ldap.url.Parse` and `Format`. The parsed `url` preserves the authority and extensions. `Search` builds a search message with default ID 1 and rejects unhandled critical extensions. The caller chooses the network grant separately. Parsing a URL never contacts a server. The library also accepts the deployed `ldaps` scheme.

## Message records

[LDAP protocol](https://www.rfc-editor.org/rfc/rfc4511) messages have `id`, `op` and optional boxed `controls`. Each control has a numeric `oid`, optional `critical` flag and optional `value` octets. Omitted values remain distinct from empty octet strings. Message IDs are positive through 2147483647. ID zero is reserved for unsolicited extended responses.

`std.ldap.Encode` produces `bytes`. `std.ldap.Decode` consumes one frame and returns `packet` with `message` and `rest`. Retain the original buffer on `need` and append more bytes. Handle `invalid` and `limit` as errors. Definite-length BER bodies are bounded to 16 MiB, length fields to four octets and decoded lists to 65536 items. The codec requires the documented record shapes and octet vectors. It does not enforce session policy.

| Operation | Fields beyond the envelope |
| --- | --- |
| `bind` | `dn` and `password` octets for simple bind, or `mechanism` and optional `credentials` octets for SASL |
| `unbind`, `abandon` | No payload for unbind. Abandon uses `target` message ID |
| `search` | Defaults are root `dn`, `scope` of `base`, `deref` 0, zero `size` and `time`, false `typesOnly`, `filter` of `(objectClass=*)` and an empty text vector of `attributes`. Other scopes are `one` and `sub` |
| `entry`, `add` | `dn` and boxed `attributes`. Each holds a `name` and boxed `values` of raw octets |
| `modify` | `dn` and boxed `changes`. Each has attribute fields and a `kind` of `add`, `delete` or `replace` |
| `modifyDN` | `dn`, `newRdn`, `deleteOld` and optional `superior` |
| `delete`, `compare` | Both use `dn`. Compare also uses `attribute` and `value` octets |
| `reference` | Text vector of `referrals` |
| `extended`, `intermediate` | `oid` and optional `value` octets. Intermediate replies can omit the OID |
| `done`, `bindResponse`, `addResponse`, `modifyResponse`, `modifyDNResponse`, `compareResponse`, `deleteResponse`, `extendedResponse` | Numeric `code`, optional `matchedDN` and `diagnostic`, and `referrals` for code 10. Bind can carry `credentials`. Extended replies can carry `oid` and `value` |

For [paged results](https://www.rfc-editor.org/rfc/rfc2696), put the `control` from `std.ldap.Page ⟨size: 100, critical: true⟩` in the search controls vector. `ReadPage` decodes the control. Apply `search std.ldap.NextPage done` on the same connection. It returns a new `message` with a fresh ID and opaque cookie, `complete` for the empty cookie or `failed` for a server error. Avoid ID collisions with other concurrent requests.

## Connections and authentication

`⎕ port std.ldap.client.OverTls spec` opens one connection through the launcher's secure grant. It sends an optional simple `bind` followed by one `request`. It returns boxed `replies`, including search entries and the final result. Check the final code. A failed login returns `bindFailed` and prevents the requested operation. The client accepts up to 4096 reply frames and 16 MiB total, including their BER headers. A declared frame that exceeds the remaining budget returns `limit` before the body is read. It never follows referrals.

See the [client fixture](../../../../library/tests/fixtures/directory/client.hap) and [loopback test](../../../../compiler/tests/app/ldap_test.go). <!-- checkout -->

For a caller-managed connection, use the [authentication state machine](https://www.rfc-editor.org/rfc/rfc4513).

1. `std.ldap.auth.Start ⟨⟩` starts anonymous. For implicit TLS pass `⟨tls: true⟩` and finish the handshake first.
2. `state std.ldap.auth.Send message` yields `sent` with bytes and the next state. Use `state std.ldap.auth.Receive message` for each decoded reply to get the next `state`. Handle `blocked` and `invalid` before writing or updating state. The state tracks outstanding IDs and SASL exchanges. The caller supplies mechanism-specific credentials and handles challenges.
3. For StartTLS send the `message` from `std.ldap.StartTLS id`. A successful response suspends LDAP until the transport verifies the peer and completes TLS. Only then call `state std.ldap.auth.Secured` with the actual `verified` flag and negotiated `version` text. The guard accepts 1.2 and 1.3 and rejects [deprecated TLS versions](https://www.rfc-editor.org/rfc/rfc8996). The built-in secure connection uses TLS 1.3. Hapanta's current stream grant has no in-place TLS upgrade, so the built-in client uses implicit TLS. The pure state machine performs no cryptography or certificate checks.
4. Simple credentials and SASL require verified TLS. An empty simple password with a named DN is blocked. [Password modification](https://www.rfc-editor.org/rfc/rfc3062) additionally requires an authenticated session. `PasswordModify` takes `id` and optional `userIdentity`, `oldPassword` and `newPassword` octets. `PasswordResponse` accepts an optional `genPasswd` on success. `ReadPassword` decodes a correlated operation. Never log the payloads.

## Entries, schema and local matching

```hapanta
"Validate and match an LDIF entry" ⊨
    records ← (std.ldap.ldif.Parse "dn: cn=Jane\nobjectClass: person\ncn: Jane\nsn: Doe\n").records
    entry ← ⊃ records[0]
    ⟨valid: "person"⟩ ≡ std.ldap.schema.Validate entry
    filter ← (std.ldap.filter.Parse "(&(cn=ja*)(sn=DOE))").filter
    ⟨match: true⟩ ≡ entry std.ldap.match.Evaluate filter
```

- [LDIF](https://www.rfc-editor.org/rfc/rfc2849) uses `std.ldap.ldif.Parse` and `Format` for boxed entries or change records. Parsed records have the operation fields above without message IDs. The reader unfolds LF and CRLF lines before recognizing comments. It groups repeated attribute names case-insensitively and treats the options as a set, retaining the first spelling and value order. The writer folds lines to 76 bytes including the continuation space. The reader accepts version 1 and versionless exports, LF or CRLF, comments, folded lines, Base64, controls and add, delete, modify and rename changes. An external value stops parsing with `external` containing the URL. Resolve such data separately under an explicit policy. The writer emits version 1 with CRLF and folds long lines.
- [Directory models](https://www.rfc-editor.org/rfc/rfc4512) and the [user schema](https://www.rfc-editor.org/rfc/rfc4519) use `std.ldap.schema.Description`, `Attribute`, `ObjectClass` and `Definitions`. The latter accepts `"attributes"`, `"classes"`, `"syntaxes"` or `"matching"`. The built-in schema includes 44 attributes and 15 classes including objectClass and top. `Validate` checks a complete entry for structural ancestry, required and allowed fields, syntax, cardinality, duplicate values and naming attributes. It does not load a server's custom subschema or enforce server-specific DIT policies.
- [Syntax and matching](https://www.rfc-editor.org/rfc/rfc4517) use `syntax std.ldap.match.Valid raw` and `rule std.ldap.match.Compare ⟨left: bytes, right: assertion⟩`. Use a numeric OID or the name in the definitions table. A comparison returns `order` or `undefined`. Only zero versus nonzero matters for equality rules. `Evaluate` accepts a complete entry and parsed filter. It preserves undefined results under negation and combines them with LDAP's three-valued AND and OR. Approximate matching uses equality. Unsupported syntax validation returns false. Binary Fax and JPEG content is opaque to this package. The local rules do not reproduce vendor-specific matching, every BER naming syntax or the full semantics of list and keyword matching.
- [String preparation](https://www.rfc-editor.org/rfc/rfc4518) uses `mode std.ldap.match.Prepare word`, with `"ignore"`, `"exact"`, `"numeric"` and `"telephone"`. The implementation uses [RFC 3454](https://www.rfc-editor.org/rfc/rfc3454) assignment, prohibition and folding data, the RFC 4518 combining-mark table and the standard library's NFKC normalizer. The normalizer uses Hapanta's current Unicode tables, so this is not a historical Unicode 3.2 normalization engine.
