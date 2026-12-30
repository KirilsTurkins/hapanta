# Encodings and identifiers

[Library](../../README.md) · [Guides](../README.md) · [std.encoding](../../modules.md#encoding) · [Formats packages](../../packages.md#formats)

Choose a byte encoding for transport, an identifier for a record or a URI template for a request. Encode text as UTF-8 before passing it to a byte codec.

[Properties](properties.md)

## Text and binary data

Use UTF-8 to turn text into bytes. Use `std.bytes.Hex` for lowercase output or `std.bytes.HexUpper` for uppercase. `std.bytes.Base64` includes padding, while `std.bytes.Base64Url` omits it. Decode each layer before using the payload.

```hapanta
"A UTF-8 payload survives hexadecimal transport" ⊨
    data ← std.text.Utf8 "A¢"
    "41C2A2" ≡ std.bytes.HexUpper data
    ⟨bytes: raw⟩ ↞ std.bytes.Unhex "41c2a2"
    (std.text.FromUtf8 raw) ≡ ⟨decoded: "A¢"⟩
```

## Identifiers and references

For UUIDs, use `std.data.uuid.Parse` to validate text and `std.data.uuid.Format` for the canonical spelling. Use `std.uri.template.Expand` for URI templates and `std.uri.iri.ToUri` to convert internationalized references.

[URI templates](https://www.rfc-editor.org/rfc/rfc6570.txt) preserve valid percent escapes in literal text and encode non-ASCII characters as UTF-8 percent triplets. A reserved expansion such as `{+path}` preserves slashes and complete escapes in the supplied path. A simple expansion encodes them.

```hapanta
"Keep path separators separate from a query value" ⊨
    values ← ⟨path: "docs/a%20b", q: "a/b"⟩
    ⟨expanded: value⟩ ↞ "/{+path}{?q}" std.uri.template.Expand values
    value ≡ "/docs/a%20b?q=a%2Fb"
```

For imported records, keep the same namespace and canonical name bytes across runs of `V3` or `V5`. For receipts, mint a client token once with `NewV4` and an event identifier with `NewV7` for each event. Use a separate sequence if events within a millisecond need a defined order.

For example, `std.data.uuid.Timestamp (std.data.uuid.Parse "017f22e2-79b0-7cc3-98c4-dc0c0c07398f").uuid` gives `⟨milliseconds: 1645557742000⟩`. A caller with an entropy grant can use `⎕ env.entropy std.data.uuid.NewV7 1645557742000`. The caller supplies the clock.

See the [UUID input bounds and failure cases](../../catalog/encodings.md#uuids-in-network-order). <!-- checkout -->
