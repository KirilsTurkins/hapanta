# Data interchange

[Library](../../README.md) · [Guides](../README.md) · [std.formats](../../modules.md#formats) · [Formats packages](../../packages.md#formats)

These operations run entirely in Hapanta. Pass positional UTF-8 bytes to document readers and text to queries and schemas. Supply byte vectors directly to CBOR readers. No call opens a file or resolves a remote reference.

[Format contracts](../../catalog/formats.md) <!-- checkout -->

[JSON](#json-documents-and-locations) · [GeoJSON](#geospatial-data) · [CSV](#csv-records-and-fragments) · [CBOR](#cbor-items-and-sequences) · [CDDL](#validate-cbor-with-cddl) · [YAML](#yaml-streams-and-media-types)

## JSON documents and locations

When a reply has no fixed schema, parse it once and pass the cursor to
`std.formats.json.Unpack`. The `decoded` result uses records and ordinary
vectors for compatible scalar items, including records with variable length
vector fields. Mixed and nested arrays retain boxed items. Integers decode
as exact integers and fractions or exponents as binary64. Use `Raw` for the
original number lexeme. Compare a null field with `std.formats.json.null`.
This value encodes as JSON null, and remains distinct from an empty object
and an absent field. The unpacker returns `unsupportedKey` for empty names
or names containing a dot or NUL. Use `At` on the cursor for such keys.

`std.formats.json.Parse` reads one [JSON text](https://www.rfc-editor.org/rfc/rfc8259). The default budgets are 16 MiB, depth 128, 100,000 items and 1,024 digits. Use `ParseWithin` for another budget. The reader rejects duplicate decoded names and lone surrogate escapes. `At` accepts a zero-based integer on arrays, including a negative index counted from the end. Use `¯1` for the last item. `Raw` preserves the selected value's original bytes, including whitespace within a container.

A [JSON Pointer](https://www.rfc-editor.org/rfc/rfc6901) starts with a slash or is empty for the root. An empty segment selects an empty key. Escape a tilde as `~0` and a slash as `~1`. Array indices are nonnegative decimal integers with no leading zeroes. A numeric object key remains text. `Fragment` expects the leading hash and percent-decodes once before processing pointer escapes. Use this representation only when the enclosing media type defines it.

```hapanta
"Distinguish JSON null from an absent key" ⊨
    ⟨parsed: root⟩ ↞ std.formats.json.Parse b"{\"a/b\":{\"first name\":[null]}}"
    ⟨found: child⟩ ↞ root std.formats.json.Fragment "#/a~1b/first%20name/0"
    (std.formats.json.Kind child) ≡ "null"
    (root std.formats.json.Pointer "/missing") ≡ ⟨absent: ⟨⟩⟩
    (root std.formats.json.Pointer "/~2") ≡ ⟨invalidPointer: ⟨⟩⟩
```

## Edit and compare

Use [JSON Patch](https://www.rfc-editor.org/rfc/rfc6902) for ordered changes. Pass a parsed array of objects. Every operation requires an `op` and a `path`. Evaluation uses the result of the preceding operation. A failed operation returns `⟨failed: index⟩` with its zero-based position and no intermediate document. A non-array patch returns `invalidPatch`. The original cursor stays valid.

| Operation | Additional field | Effect |
| --- | --- | --- |
| `add` | `value` | Set a member, insert before an array position or append at `/-`. The parent must exist. |
| `remove` | | Remove an existing value. Removing the root yields `removed`. |
| `replace` | `value` | Replace an existing value, including the root. |
| `copy` | `from` | Read a second pointer and add its value at the destination. |
| `move` | `from` | Remove the source before resolving the destination. A move into a descendant fails. |
| `test` | `value` | Compare strings and object names by scalar, arrays in order, objects independent of order and numbers by exact decimal value. |

[Merge Patch](https://www.rfc-editor.org/rfc/rfc7396) takes a parsed replacement or a mapping of changes. Object members merge recursively, a null member deletes its key and an array replaces the whole array. A top-level null replaces the document with null. Choose JSON Patch when an object member must be set to null.

```hapanta
"Append a label and remove an obsolete key" ⊨
    ⟨parsed: root⟩ ↞ std.formats.json.Parse b"{\"tags\":[],\"old\":1}"
    ⟨parsed: ops⟩ ↞ std.formats.json.Parse b"[{\"op\":\"add\",\"path\":\"/tags/-\",\"value\":\"ready\"}]"
    ⟨parsed: added⟩ ↞ root std.formats.json.Patch ops
    ⟨parsed: delta⟩ ↞ std.formats.json.Parse b"{\"old\":null}"
    ⟨parsed: result⟩ ↞ added std.formats.json.MergePatch delta
    (std.formats.json.Raw result) ≡ b"{\"tags\":[\"ready\"]}"
```

## Query a document

[JSONPath](https://www.rfc-editor.org/rfc/rfc9535) returns `⟨matches: nodes⟩`. An empty result is a successful selection. Duplicate matches remain in order. Object children follow source order. The root is `$`, the candidate in a filter is `@`, and `..` visits descendants in preorder.

| Query | Meaning |
| --- | --- |
| `$.orders[*].id` | Every order's identifier |
| `$['orders'][0,-1]` | First and last order, even when both refer to one item |
| `$.orders[::-1]` | Entries in reverse order |
| `$..price` | Every member named price |
| `$.orders[?@.paid == true && @.total >= 10]` | Compare two fields on each candidate |
| `$.orders[?@.paid]` | Test presence, including a field with value false or null |
| `$.orders[?count(@.items[*]) > 1]` | Count selected nodes |

For compiled capture groups, substitution and splitting outside JSONPath, see [regular expressions](../text/processing.md#compile-a-regular-expression).

The filter functions are `count`, `value`, `length`, `match` and `search`. The last two match a complete string or a substring. The same [I-Regexp](https://www.rfc-editor.org/rfc/rfc9485) engine is available directly. Use `std.text.iregexp.Valid` to check a pattern, `Match` for a complete match and `Search` for a substring. Invalid patterns return false. Unicode general categories and their complements use `\p{…}` and `\P{…}`. The characters ^ and $ are literals outside classes. The engine allows 512 pattern scalars, 32 levels of groups and six digits in each explicit repetition bound. Queries are limited to 8,192 bytes and a segment may produce up to 100,000 matches. This evaluator does not implement all RFC 9535 static type checks.

```hapanta
"Select a field from every qualifying record" ⊨
    ⟨parsed: doc⟩ ↞ std.formats.json.Parse b"[{\"id\":1,\"total\":5},{\"id\":2,\"total\":20}]"
    ⟨matches: hits⟩ ↞ doc std.formats.json.Path "$[?@.total >= 10].id"
    1 = ≢ hits
    (ℤ std.formats.json.As hits[0]).decoded = 2
```

## Stable bytes and text sequences

`Canonicalize` implements [JCS](https://www.rfc-editor.org/rfc/rfc8785) serialization of a parsed value. It sorts names recursively in UTF-16 order, preserves array order, emits short JSON escapes and converts numbers to finite binary64. Zero has one spelling. Values outside binary64 range can yield `nonfinite`. Large integer identifiers should be strings when every digit matters. The older typed `DecodeCanonicalWithin` checks the spelling produced by Hapanta's typed encoder.

[JSON text sequences](https://www.rfc-editor.org/rfc/rfc7464) use a record separator byte (30) before each value and LF after it. `WriteSequence` takes a vector of cursors. `ParseSequence` returns boxed parse results so a damaged record does not hide the next good one. Adjacent separators are skipped. A number, boolean or null without trailing whitespace is reported as truncated. An unframed nonempty input is malformed.

```hapanta
"Read two independent records" ⊨
    ⟨parsed: root⟩ ↞ std.formats.json.Parse b"{\"z\":1.0,\"a\":2}"
    (std.formats.json.Canonicalize root).bytes ≡ b"{\"a\":2,\"z\":1}"
    ⟨records: records⟩ ↞ std.formats.json.ParseSequence std.formats.json.WriteSequence [root ⋄ root]
    2 = ≢ records
    (std.formats.json.Raw (⊃ records[1]).parsed) ≡ std.formats.json.Raw root
```

## Geospatial data

[GeoJSON](https://www.rfc-editor.org/rfc/rfc7946.html) puts longitude first. A [geographic URI](https://www.rfc-editor.org/rfc/rfc5870.html) puts latitude first. Use `Point` and `FromPoint` to change order and retain an optional altitude.

```hapanta
"Send a geographic URI as one GeoJSON sequence record" ⊨
    ⟨location: place⟩ ↞ std.geo.uri.Parse "geo:48.2,16.37,183"
    ⟨parsed: point⟩ ↞ std.geo.uri.Point place
    (std.formats.json.Raw point) ≡ b"{\"type\":\"Point\",\"coordinates\":[16.37,48.2,183]}"
    ⟨bytes: data⟩ ↞ std.geo.sequence.Write [point]
    ⟨parsed: items⟩ ↞ std.geo.sequence.Parse data
    ⟨location: recovered⟩ ↞ std.geo.uri.FromPoint items[0]
    (std.geo.uri.Format recovered) ≡ ⟨formatted: "geo:48.2,16.37,183"⟩
```

**GeoJSON.** `std.geo.json.Parse` takes UTF-8 bytes and returns `⟨parsed: node⟩` with a standard JSON cursor. It accepts all seven geometry types, Feature and FeatureCollection. Use `std.formats.json.At`, `std.formats.json.Elements` or `std.formats.json.Patch` on the cursor. `std.geo.json.Valid` checks a cursor, and `std.geo.json.Write` checks it for output and returns `⟨bytes: data⟩`. Original number spellings, foreign members and feature properties survive. JSON syntax and resource errors pass through. Invalid GeoJSON returns `⟨invalid: ⟨⟩⟩`.

Positions use WGS-84 longitude from −180 to 180 and latitude from −90 to 90. The reader retains extra numeric ordinates and treats an empty coordinates array as an empty geometry. The bounding box uses the largest position dimension. An east longitude below the west longitude indicates an antimeridian crossing. Rings need at least four positions and matching endpoints. Reading accepts either winding order. Writing requires counterclockwise exterior rings and clockwise holes. Validation covers structure and coordinate ranges. It does not check polygon self-intersections, hole containment or whether a box encloses every position. The default JSON limits apply, with decimal exponents bounded to ±1024 for coordinates.

**Sequences.** `std.geo.sequence.Parse` takes [RFC 8142](https://www.rfc-editor.org/rfc/rfc8142.html) bytes. Each JSON text must start with a record separator (0x1E) and end with LF. Embedded newlines are allowed. The result is `⟨parsed: nodes⟩`. `std.geo.sequence.Write nodes` returns `⟨bytes: data⟩` after checking every cursor. For recovery use `std.geo.sequence.Read`. It follows JSON sequence recovery rules and returns `⟨records: results⟩` with a boxed parse result per nonempty record. Inspect `⊃ results[i]` before using its cursor.

**Geographic URIs.** `std.geo.uri.Parse` takes text and returns `⟨location: place⟩`. `latitude` and `longitude` are exact numbers. `altitude` and `uncertainty` are in metres, with `⟨⟩` for missing values. `explicit` records an explicit WGS-84 label. Extension `parameters` contain lowercase names and the original escaped values. An unknown coordinate system returns `⟨unsupported: label⟩`. `std.geo.uri.Format` accepts a location with just latitude and longitude or the full record. Use integers or exact rationals with terminating decimal expansions. Decimal fields have a limit of 1024 digits.

`left std.geo.uri.Equivalent right` returns `⟨equivalent: flag⟩` for two valid URI strings. It compares normalized numbers, ignores longitude at the poles, treats ±180 as the same meridian and compares extension values as percent-decoded octets independent of parameter order. A missing altitude or uncertainty differs from zero. Point conversion carries only the two or three coordinate values. Keep uncertainty and extension parameters separately if you need them.

See the [geospatial regression cases](../../../../library/tests/cases/formats/geo.hap) for more examples. <!-- checkout -->

## CSV records and fragments

`std.formats.csv.ParseStrict` enforces the [RFC 4180](https://www.rfc-editor.org/rfc/rfc4180) ASCII grammar, CRLF between records and equal widths. Quoted cells may contain line breaks and doubled quotes. An empty byte vector represents one empty field in this mode. The existing `Parse` accepts UTF-8 and LF and treats an empty file as an empty matrix. `Write` quotes every field and emits CRLF.

[CSV fragment identifiers](https://www.rfc-editor.org/rfc/rfc7111) count rows and columns from one. A header counts as row one. Apply a fragment to the complete matrix before removing headers. `*` means the last position, ranges include both ends, and semicolons combine selections of the same kind. The mask preserves holes and counts overlaps once. Reversed and out-of-bounds selections are ignored. Ranges stop at the edge. On `invalidFragment`, ignore the fragment and use the original resource.

```hapanta
"Select the second column except for its header" ⊨
    ⟨rows: rows⟩ ↞ std.formats.csv.ParseStrict b"id,qty\r\nA,4\r\nB,7"
    ⟨mask: cells⟩ ↞ rows std.formats.csv.Fragment "#cell=2,2-*,2"
    (, rows)[, cells] ≡ "4"‿"7"
    (rows std.formats.csv.Fragment "#row=1;3").mask ≡ 3‿2 ⍴ true‿true‿false‿false‿true‿true
```

## CBOR items and sequences

[CBOR](https://www.rfc-editor.org/rfc/rfc8949) retains distinctions that disappear in a conversion through JSON. `Parse` consumes exactly one item. `ParseWithin` accepts a record with `bytes` and a `limits` record containing `bytes`, `depth` and `items`. Defaults are 16 MiB, 128 levels and 100,000 items. Nesting counts the root as level one and is capped at 128. Each chunk in an indefinite byte or text string consumes one item and each text chunk must be valid UTF-8 by itself. Errors carry a zero-based byte position or a limit name.

| Kind | Inspection |
| --- | --- |
| `uint`, `nint` | `Value` returns an exact integer through both 64-bit argument limits. |
| `bytes`, `text` | `Value` joins indefinite chunks. Each text chunk must be valid UTF-8. |
| `array`, `map` | `Value` gives the length. `Elements` returns cursors and `Entries` returns key and value cursors. |
| `tag` | `Value` gives the tag number. `Elements` returns the wrapped item in a one-element vector. |
| `float`, `boolean` | `Value` yields binary32 for half and single precision, binary64 for double, or a flag. |
| `simple`, `null`, `undefined` | `Value` returns the simple value code. Use `Kind` to distinguish it from an integer. |

`Encode` maps octet vectors to byte strings, other arrays to arrays, records to text-keyed maps and unit to null. `Raw` preserves the original item. `Write` uses definite lengths and minimal integer arguments while retaining float widths and map order. This is a well-formedness reader. Applications decide whether to accept repeated map keys, unknown tags and nonfinite numbers. No automatic deterministic map sorting or tag-specific decoding occurs.

[CBOR sequences](https://www.rfc-editor.org/rfc/rfc8742) concatenate complete items. `ParseSequence` applies a shared budget and rejects a partial last item. `WriteSequence` takes a cursor vector. There is no delimiter for resynchronizing after a corrupt item.

```hapanta
"Keep a binary payload separate from its text label" ⊨
    bytes ← (std.cbor.Encode "sample") , std.cbor.Encode b"ABC"
    ⟨items: items⟩ ↞ std.cbor.ParseSequence bytes
    "text" ≡ std.cbor.Kind items[0]
    "bytes" ≡ std.cbor.Kind items[1]
    b"ABC" ≡ std.cbor.Value items[1]
    bytes ≡ std.cbor.WriteSequence items
```

## Binary formats and typed arrays

### Shaped arrays

[CBOR typed arrays](https://www.rfc-editor.org/rfc/rfc8746) store a vector in one byte string. `std.cbor.array.Encode` chooses the tag from a signed or unsigned 8-, 16-, 32- or 64-bit integer form, or from binary32 or binary64. Byte order defaults to big-endian. Higher ranks carry the shape in row-major order. With `EncodeWith`, the flags `little` and `column` independently change byte order and traversal order. Use `clamped` with unsigned octets to signal clamping to a recipient.

```hapanta
"Transfer a matrix without changing the order of its axes" ⊨
    samples ← 2‿3 ⍴ 1u16‿2u16‿3u16‿4u16‿5u16‿6u16
    ⟨bytes: wire⟩ ↞ ⟨little: true, column: true⟩ std.cbor.array.EncodeWith samples
    ⟨array: a⟩ ↞ std.cbor.array.Decode wire
    a.layout = 1040
    a.tag = 69
    a.values ≡ samples
    (std.cbor.array.Write a).bytes ≡ wire
```

`Write` accepts the record returned by `Decode`. Layout 0 is a vector, 40 is row-major and 1040 is column-major. Dimensions must be positive and their product must match the cell count. For binary16 the cells are raw unsigned 16-bit words. For binary128 each cell is a boxed vector of 16 big-endian octets. This preserves NaN payloads. Ordinary nested storage (tag field 0) and homogeneous storage (41) contain CBOR cursors. The application defines what counts as homogeneous.

### Tagged CBOR values

These encoders return a record with a `bytes` field. Pass a complete byte vector to each module's `Decode`. Check the result variant before reading its fields.

| Module | Input and output |
| --- | --- |
| [std.cbor.date](https://www.rfc-editor.org/rfc/rfc8943) | `Encode` counts days since 1970-01-01 (tag 100). `Text` stores a full date (1004). Both decode to a `date` record with year, month and day in the calendar library's range. |
| [std.cbor.time](https://www.rfc-editor.org/rfc/rfc9581) | `Encode` accepts an instant (1001), `Duration` an elapsed interval (1002) and `Period` exactly two of `start`, `end` and `duration` (1003). The corresponding results are `time`, `duration` and `period`. Each present endpoint includes exact `seconds`, numeric `scale` and the original `map` cursor. Missing fields are unit. |
| [std.cbor.ip](https://www.rfc-editor.org/rfc/rfc9164) | Supply an `address` with `family` and `bytes`, plus optional `prefix` and integer or text `zone`. Set `network` to true with a prefix to mask host bits and omit trailing zero octets. The decoded `ip` contains a full-width address. |
| [std.cbor.oid](https://www.rfc-editor.org/rfc/rfc9090) | `Encode` and `Relative` accept integer arc vectors. `Enterprise` takes the full identifier under 1.3.6.1.4.1. The decoded `oid` contains the tag and expanded arcs. Factored tags expose a `container` with the original node and boxed children for array items or map keys. |
| [std.cbor.storage](https://www.rfc-editor.org/rfc/rfc9277) | Supply a protocol tag on the left of `Wrap` for one item, `Label` for a sequence or `Envelope` for opaque bytes. The `stored` result has `kind`, `tag` and `bytes`. `ContentTag` and `ContentFormat` convert between tag numbers and Content-Format IDs from 0 to 65024. |

Time readers accept integer, floating-point, decimal and binary fractional bases. Exponent magnitudes and bignum byte lengths are bounded at 4096. Unknown critical keys fail. The reader preserves elective data and reports the time scale without converting between UTC and TAI. Applications interpret zone and calendar metadata. To retain the exact representation of a validated item, pass its tagged CBOR cursor to `std.cbor.time.Write`.

```hapanta
"Read an enterprise identifier from a labelled item" ⊨
    arcs ← 1‿3‿6‿1‿4‿1‿32473
    ⟨bytes: oid⟩ ↞ std.cbor.oid.Enterprise arcs
    ⟨tag: tag⟩ ↞ std.cbor.storage.ContentTag 60
    ⟨bytes: data⟩ ↞ tag std.cbor.storage.Wrap oid
    ⟨stored: item⟩ ↞ std.cbor.storage.Decode data
    (std.cbor.oid.Decode item.bytes).oid.arcs ≡ arcs
```

### External Data Representation

[XDR](https://www.rfc-editor.org/rfc/rfc4506) needs an agreed type on each side. Place a primitive name or descriptor record to the left of `std.formats.xdr.Encode`, `std.formats.xdr.Decode` or `std.formats.xdr.Read`. Decode requires one complete value. Read returns a `read` record with `value` and `rest`. Both check bounds and zero padding. Descriptors are supplied as Hapanta values. There is no XDR declaration parser.

| Type | Representation |
| --- | --- |
| `int`, `uint`, `hyper`, `uhyper`, `bool`, `void` | Signed and unsigned 32- and 64-bit integers, a flag or unit |
| `float`, `double`, `quadruple` | Binary32, binary64 or 16 raw octets in network order |
| `string`, `opaque` | Counted ASCII text or octets. A descriptor can specify a `max` or a fixed `length` for opaque data. |
| `array`, `struct` | Boxed vectors. An array has an `element` type and optional fixed `length` or variable `max`. A struct has boxed `fields` in order. |
| `enum`, `union` | An enum lists allowed integer `values`. A union specifies a `switch` type, matching `tags` and boxed `arms`, and an optional `default` type. Its value has `tag` and `value` fields. |
| `optional` | Specify an `element` type. Use unit for absence or wrap a present value in a `some` field. |

```hapanta
"Read a length-prefixed XDR array" ⊨
    schema ← ⟨kind: "array", element: "int", max: 8⟩
    readings ← [⊂ 12 ⋄ ⊂ ¯5]
    ⟨bytes: data⟩ ↞ schema std.formats.xdr.Encode readings
    ⟨decoded: values⟩ ↞ schema std.formats.xdr.Decode data
    values ≡ readings
```

Nesting is bounded at 64 levels. The decoder admits up to 100,000 values below the root, including discriminants.

## Validate CBOR with CDDL

`std.cbor.cddl.Parse` takes schema text, with the first rule as the entry point. `schema std.cbor.cddl.Validate item` returns a flag. The supported [CDDL](https://www.rfc-editor.org/rfc/rfc8610) profile covers named types, choices, integer ranges, literal values, primitive types, maps, arrays, occurrence bounds, major types, tags and simple values. Supported controls include `.size`, `.lt`, `.le`, `.gt`, `.ge`, `.eq` and `.ne`. Text size counts UTF-8 bytes. [RFC 9682](https://www.rfc-editor.org/rfc/rfc9682) supplies the updated syntax for computed head numbers and braced Unicode escapes.

[RFC 9165](https://www.rfc-editor.org/rfc/rfc9165) adds `.plus` for numeric constants, `.cat` for concatenation and `.det` for concatenation after removing common indentation. Use `.abnf` to match Unicode scalars and `.abnfb` to match octets. The controller starts with an expression, followed by any rules it uses, including core rules. The bounded evaluator supports alternatives, repetition, options, case-sensitive and insensitive literals, numeric ranges and incremental definitions. Use consuming recursion and supply executable ABNF in place of prose values.

With `.feature`, `Validate` enables all labels. Use `⟨schema: rule, features: ["names"]⟩ std.cbor.cddl.ValidateWith item` to enable only the listed labels. The controls `.sdnv`, `.sdnvseq` and `.oid` also check byte strings against the decoded integer or arc description.

Generic type rules such as `pair<K,V> = [K, V]` take arguments at the use site, for example `pair<tstr, uint>`. The `/=` operator extends an existing type with a choice. Use comma-separated fields and disjoint map keys. Unknown names fail validation. Group extensions, the full prelude and several control operators are outside this profile. Schema limits are 65,536 bytes, 4,096 tokens and 64 nested type expressions.

```hapanta
"Validate a bounded reading" ⊨
    ⟨schema: rule⟩ ↞ std.cbor.cddl.Parse "reading = { id: uint, value: 0..100 }"
    ⟨parsed: reading⟩ ↞ std.cbor.Parse std.cbor.Encode ⟨id: 4, value: 75⟩
    rule std.cbor.cddl.Validate reading
```

## YAML streams and media types

The parser uses [YAML 1.2.2](https://yaml.org/spec/1.2.2/) syntax and a finite tree of JSON-compatible values. [RFC 9512](https://www.rfc-editor.org/rfc/rfc9512) defines `application/yaml`, the structured `+yaml` suffix and fragment semantics. `MediaType` recognizes these names case-insensitively and ignores parameters. It does not interpret a charset parameter.

See the [settings contract](../../catalog/formats.md#yaml) for block and flow syntax, folding, scalar resolution and type binding. <!-- checkout -->

`ParseStream` accepts UTF-8, document markers and a `%YAML 1.2` directive before an explicit start. Each boxed document has a `root` cursor and its own anchor scope. A pointer requires exactly one document. An anchor fragment searches the stream and reports ambiguity if several nodes share a name. The reader supports block and flow anchors and aliases to earlier completed nodes. It limits expansion, rejects cycles and does not construct custom objects. Explicit scalar tags include `!!str`, `!!int`, `!!float`, `!!bool` and `!!null`. Non-text keys, application-specific tags and recursive graphs are outside this profile.

```hapanta
"Resolve an alias and a pointer into the same document" ⊨
    ⟨documents: docs⟩ ↞ std.formats.yaml.ParseStream b"port: &http 8080\ncopy: *http\n"
    ⟨found: first⟩ ↞ docs std.formats.yaml.Fragment "#*http"
    ⟨found: second⟩ ↞ docs std.formats.yaml.Fragment "#/copy"
    (ℤ std.formats.json.As first).decoded = 8080
    (ℤ std.formats.json.As first) ≡ ℤ std.formats.json.As second
```

## Check external configuration

`std.formats.jsonc.Parse` and `std.formats.json5.Parse` take up to 1 MiB of UTF-8 bytes and return a `parsed` cursor for the [JSON operations](#json-documents-and-locations). Both accept line and block comments. JSONC keeps the strict JSON comma rules. The JSON5 reader also accepts single-quoted and continued strings, ASCII identifier keys, hexadecimal integers, leading plus signs, leading or trailing decimal points and trailing commas. It targets finite JSON values. Normalization changes spelling and byte offsets. Unicode identifiers and nonfinite numbers are outside this subset.

```hapanta
"Check a configuration before accessing it" ⊨
    ⟨parsed: schema⟩ ↞ std.formats.json.Parse b"{\"type\":\"object\",\"required\":[\"n\"],\"properties\":{\"n\":{\"type\":\"integer\",\"minimum\":1}},\"additionalProperties\":{\"type\":\"string\"}}"
    ⟨parsed: config⟩ ↞ std.formats.json5.Parse b"{n: 0x10, label: 'daily', /* batch size */}"
    (schema std.formats.jsonschema.Validate config).valid
    ⟨found: count⟩ ↞ config std.formats.json.At "n"
    (ℤ std.formats.json.As count).decoded = 16
```

`jsonschema.Validate` takes two JSON cursors and distinguishes `valid: false` from `invalidSchema`. The subset includes boolean schemas, `type` as a name or a nonempty array of distinct names, `enum`, `const`, numeric bounds, size bounds for strings, arrays and objects, a single `items` schema, `properties`, `required` and a boolean or nested schema for [`additionalProperties`](https://json-schema.org/draft/2020-12/json-schema-core#section-10.3.2.3). The additional schema applies only to names absent from `properties`. String sizes count Unicode scalars. Numeric equality and ordering compare decimal tokens directly. Use [schema composition](https://json-schema.org/draft/2020-12/json-schema-core#section-10.2.1) to combine constraints with `allOf`, `anyOf`, `oneOf` and `not`. All branches must be valid schemas even when a different branch matches. The reader accepts `title` and `description` annotations and rejects unsupported keywords, including references.

```hapanta
"Allow null or a strictly positive integer" ⊨
    ⟨parsed: schema⟩ ↞ std.formats.json.Parse b"{\"type\":[\"null\",\"integer\"],\"exclusiveMinimum\":0}"
    Check v ← (schema std.formats.jsonschema.Validate (std.formats.json.Parse v).parsed).valid
    Check b"null"
    Check b"1e2"
    ¬ Check b"0"
    ¬ Check b"1.2"
```

`std.formats.dotenv.Parse` takes text and returns ordered `entries` with `key` and `value`. It accepts portable names, an optional `export` prefix, single-line values, JSON double quotes, literal single quotes and space-separated comments. It leaves dollar signs untouched and never reads or sets the environment. `std.formats.hcl.Parse` reads one assignment, opening block or closing brace per line. Each boxed row in `settings` has an enclosing `path` of boxed blocks, a `key` and a JSON cursor in `value`. A block uses an ASCII identifier and up to two JSON-quoted labels, which may contain spaces or comment characters. Nest at most 48 blocks. Values must be literal JSON. Expressions, templates and heredocs are excluded. Both readers report invalid input by one-based line number.

## TOML settings

`std.formats.toml.Parse` returns ordered boxed `settings` or an `invalid` line number starting at one. Use the actual key text in `key` and a canonical dotted path in `section`. A dot inside a quoted path component belongs to that component. Arrays hold boxed elements. An inline table uses `⟨table: rows⟩`. Empty sections and each element of an array of tables use the same representation.

```hapanta
"Open a nested service configuration and write it back" ⊨
    input ← "[[service]]\nname='store'\n[service.schedule]\nopen=08:30\n[[service]]\nname='api'"
    ⟨settings: rows⟩ ↞ std.formats.toml.Parse input
    services ← (⊃ rows[0]).value
    row ← ⊃ (⊃ services[0]).table[1]
    row ≡ ⟨section: "schedule", key: "open", value: ⟨time: "08:30:00"⟩⟩
    ⟨formatted: word⟩ ↞ std.formats.toml.Format rows
    ⟨settings: rows⟩ ≡ std.formats.toml.Parse word
```

Use signed 64-bit integers, finite binary64 values, flags and text directly. For infinity and NaN use `⟨float: "inf"⟩` or `⟨float: "nan"⟩` with an optional sign in the text. An integer can use decimal, hexadecimal, octal or binary syntax. Separators must lie between digits of the same radix. Basic and literal strings support single and triple quotes. Arrays and inline tables may span lines and contain comments and trailing commas.

A local date carries `date` with a Gregorian calendar record in years 1–9999. A clock adds `time` as `HH:MM:SS` with all supplied fractional digits. Offset date-times include `offset` as `Z` or signed hours and minutes. A clock alone has no offset. Seconds range from 00 to 59. Formatting validates the complete result and returns `⟨invalid: ⟨⟩⟩` on inconsistent rows.

## Read tagged values

`std.formats.plist.Decode` accepts XML 1.0 property lists with `version="1.0"`, arrays, dictionaries, strings, integers, reals and booleans. A dictionary contains boxed key and value records, an array contains boxed values. The reader recognizes the fixed Apple public declaration without fetching a DTD. Binary plists, dates and data blobs are outside this reader.

`std.formats.edn.Parse` and `std.formats.ion.Parse` accept one UTF-8 value of at most 1 MiB, nested at most 64 levels. Both preserve integer, string, boolean, null and simple symbol tags. EDN supports keywords, lists, vectors, maps with string or keyword keys and semicolon comments. Ion text supports lists, parenthesized sequences, structs with string or symbol keys and both line and block comments. [Ion](https://amazon-ion.github.io/ion-docs/docs/spec.html) retains repeated fields. [EDN](https://github.com/edn-format/edn) rejects duplicate keys, distinguishing a keyword from a string of the same spelling. Each collection holds boxed children or boxed key and value pairs. These readers omit floats, tagged literals, annotations, binary Ion and multi-value streams.

## Protocol Buffers

Use `std.formats.protobuf.Encode` with a boxed vector of occurrences to preserve their order. A scalar uses `⟨number, type, value⟩`. Integers and enum numbers use exact integers, floating fields use `f32` or `f64`, Boolean fields use flags and binary data uses byte vectors. With a schema, the writer checks field numbers, types and required values and can group adjacent numeric repetitions.

```hapanta
"Read packed and ordinary samples with one field descriptor" ⊨
    rule ← ⟨number: 1, type: "sint32", repeated: true, packed: true⟩
    schema ← [⊂ rule]
    data ← 8u8‿1u8‿10u8‿2u8‿2u8‿3u8
    ⟨fields: fields⟩ ↞ schema std.formats.protobuf.Decode data
    ¯1‿1‿¯2 ≡ {(⊃ ⍵).value}¨ fields
    ⟨bytes: zip⟩ ↞ std.formats.protobuf.Encode ⟨schema: schema, fields: fields⟩
    zip ≡ 10u8‿3u8‿1u8‿2u8‿3u8
```

For an inline schema, put nested descriptors in the `fields` of a `message` or a message-valued `map`. Use `keyType` and `valueType` on map descriptors and occurrences. A map value is `⟨key, value⟩`. Both fields must be present in an inline-schema entry. Give alternative fields the same nonempty `oneof` name. Select `repeated: false` for a singular field or `required: true` to require its presence. Without those labels the inline reader preserves ordinary scalar and message occurrences.

For a compiled proto2 or proto3 schema, export a [descriptor set with imports](https://protobuf.dev/programming-guides/techniques/#self-description). Pass its bytes on the right of `"acme.Event" std.formats.protobuf.Descriptor`. The returned `schema` contains the selected `message` name, boxed `messages` and boxed `enums`. Give this schema to `Decode` or the schema-aware `Encode`. References by name allow recursive message types. Known fields retain wire numbers, including unknown numeric values of an enum. Unknown fields are skipped after validation.

## Exchange binary records

MessagePack array and map counts below 16 use the fixed header. Counts from 16 through 65535 use two bytes and larger counts use four. A map counts pairs. Each nested container adds one level, up to 64. See the [boundary cases](../../../../library/tests/cases/formats/messagepack.hap) for nested and truncated examples. <!-- checkout -->

The following operations accept positional bytes. They do not generate code from an external schema.

| Module | Wire profile |
| --- | --- |
| `std.formats.thrift` | `Encode` and `Decode` handle a binary struct, `EncodeCompact` and `DecodeCompact` a compact struct. Each field has a signed 16-bit `id`, `type` and `value`. Types include `bool byte i16 i32 i64 double binary uuid struct list set map`. See the [nested fields and RPC guide](../messaging/rpc.md#apache-thrift). |
| `std.formats.capnp` | `Encode` accepts a pointer tree or the data section of a root struct in whole eight-byte words. `Decode` returns `data` for a data-only struct and `root` for other pointers. Sibling pointers can share a target. A cycle on the active path returns `⟨limit: "traversal"⟩`. See the [packing, text and RPC examples](../messaging/rpc.md). |
| `std.formats.sbe` | `Encode` takes `template`, `schema`, `version` and a fixed byte `block`. `Decode` returns `message`. The four little-endian 16-bit fields begin with the exact body length. Each field must be below 65535. Groups and variable-length fields are excluded. |
| `std.formats.asn1` | Use `"ber"` or `"der"` on the left of `Decode`. It returns `value` with the identifier octet `tag` and canonical content bytes `body`. `Encode` emits DER. The 1 MiB, depth-48 subset covers BOOLEAN, INTEGER, BIT STRING, OCTET STRING, NULL, OBJECT IDENTIFIER (up to 128 content octets), UTF8String, SEQUENCE and low-number context-specific tags. Indefinite constructed BER values are normalized. DER must already be canonical for the supported types. The caller supplies the semantics of implicit tags. |

[Configuration cases](../../../../library/tests/cases/formats/literal-config.hap) · [Wire records](../../../../library/tests/cases/formats/wire-records.hap) · [Cap’n Proto pointer and framing cases](../../../../library/tests/cases/formats/capnp.hap) · [JSON variants](../../../../library/tests/cases/formats/json-variants.hap) <!-- checkout -->

## Verify an interchange boundary

Check the reply tag before reading a value. Keep the original bytes separately if you need source fidelity. For example, JSONC and JSON5 build cursors over normalized JSON, so `Raw` can differ from the input even when the input contains no comments.

| Boundary | Invariant to check |
| --- | --- |
| [JSON](https://www.rfc-editor.org/rfc/rfc8259.html), [JSONC](https://jsonc.org/), [JSON5](https://json5.org/) | A quoted run ends at the first unescaped quote. A backslash passes control to the escape reader. Comment removal must preserve token separation. |
| [YAML](https://yaml.org/spec/1.2.2/#51-character-set) and [XML](https://www.w3.org/TR/xml/) | Check characters in comments before discarding them. YAML quoted values admit non-C0 characters that are forbidden in plain text. |
| [FlatBuffers](https://flatbuffers.dev/internals/) and [Arrow](https://arrow.apache.org/docs/format/Columnar.html) | The signed vtable distance permits either direction. Both half-open spans must fit the input and be disjoint. A present field must fit the table width. |
| [Cap’n Proto](https://capnproto.org/encoding.html#packing) and [SBE](https://fixtrading.org/standards/simple-binary-encoding-sbe/) | Each zero tag represents one word plus its unsigned count. For `n = 256q + r` zero words emit `q` full runs and one run of count `r − 1` only when `r > 0`. The SBE block occupies exactly the bytes after the eight-byte header. |
| [MessagePack](https://github.com/msgpack/msgpack/blob/master/spec.md), [Thrift](https://github.com/apache/thrift/blob/master/doc/specs/thrift-compact-protocol.md) and [Avro](https://avro.apache.org/docs/1.12.0/specification/) | A map needs at least two encoded values per pair. Each supported Avro primitive consumes at least one byte. Reject impossible counts before iterating, then validate each value and the final offset. |
| [NumPy](https://numpy.org/doc/stable/reference/generated/numpy.lib.format.html), [netCDF](https://docs.unidata.ucar.edu/netcdf-c/current/file_format_specifications.html) and [HDF5](https://support.hdfgroup.org/documentation/hdf5/latest/_f_m_t3.html) | Check declared lengths before slicing. Reject duplicate NPZ member names and ambiguous HDF5 dataset layouts. |
| [ONNX](https://onnx.ai/onnx/repo-docs/IR.html), [GGUF](https://github.com/ggml-org/ggml/blob/master/docs/gguf.md) and [SafeTensors](https://huggingface.co/docs/safetensors/index) | A decoded shape must agree with the stored payload. Accept only the inline types and layouts listed in the [model guide](models.md). |
| [Office packages](https://ecma-international.org/publications-and-standards/standards/ecma-376/), [OpenDocument](https://docs.oasis-open.org/office/OpenDocument/v1.3/os/part2-packages/OpenDocument-v1.3-os-part2-packages.html) and [EPUB](https://www.w3.org/TR/epub-33/) | Apply the extraction budget before interpreting XML. Require unique parts and resolve slide identifiers within the package. |

The [catalog](../../catalog/formats.md) defines the supported profiles. The [interoperability cases](../../../../library/tests/cases/formats/interoperability.hap) show how to carry a label between Protobuf, Avro, BSON and MessagePack and how to inspect an Arrow schema through FlatBuffers. <!-- checkout -->

Reproducible evidence in the checkout <!-- checkout -->

- JSON, JSONC, JSON5 · [Long strings, comment boundaries and schema application](../../../../library/tests/cases/formats/json-variants.hap) <!-- checkout -->
- YAML and XML · [YAML control characters and limits](../../../../library/tests/cases/formats/yaml.hap) and [XML names, bindings and budgets](../../../../library/tests/cases/formats/xml.hap) <!-- checkout -->
- FlatBuffers and Arrow · [Column offsets, malformed spans and forward vtables](../../../../library/tests/cases/formats/columnar.hap) <!-- checkout -->
- Cap’n Proto and SBE · [Independent header and run construction in Go](../../../../compiler/tests/app/publishing_formats_test.go) <!-- checkout -->
- MessagePack, Thrift and Avro · [Serialization cases](../../../../library/tests/cases/formats/serialization.hap) and [wire records](../../../../library/tests/cases/formats/wire-records.hap) <!-- checkout -->
- NumPy, netCDF and HDF5 · [Scientific arrays](../../../../library/tests/cases/formats/scientific.hap) and [independent readers](../../../../compiler/tests/app/data_engineering_test.go) <!-- checkout -->
- ONNX, GGUF and SafeTensors · [Model interoperability tests](../../../../compiler/tests/app/model_formats_test.go) <!-- checkout -->
- Office packages, OpenDocument and EPUB · [Document cases](../../../../library/tests/cases/formats/publications.hap) and [publishing tests](../../../../compiler/tests/app/publishing_formats_test.go) <!-- checkout -->

For a local cost comparison, build [the codec fixture](../../../../library/tests/benchmarks/codec_cost.hap) at each revision with `--grant stdout --grant timer`. Alternate the executables on the same host. Each printed number is the median of seven elapsed samples in nanoseconds after one warm-up. These small inputs exercise particular paths. Use your own record sizes, escaping patterns and compression ratios for capacity planning. <!-- checkout -->
