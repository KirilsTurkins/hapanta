# Java properties files

[Library](../../README.md) · [Guides](../README.md) · [std.formats](../../modules.md#formats) · [Formats packages](../../packages.md#formats)

Use `std.formats.properties` to read or generate `application.properties` and other line-oriented key-value files. The grammar follows [Java 25 Properties](https://docs.oracle.com/en/java/javase/25/docs/api/java.base/java/util/Properties.html). Keys are literal strings. Dots, hyphens and bracketed indices are preserved. For example, `servers[0].host` is one key.

[Source](../../../../library/packages/formats/properties/properties.hap) · [Byte encodings](encodings.md)

## Read and override application settings

```hapanta
"Overlay the deployment settings on the shipped defaults" ⊨
    base ← "spring.application.name=desk\nwatches.limit=4\n"
    ⟨properties: defaults⟩ ↞ std.formats.properties.Parse base
    ⟨properties: deployment⟩ ↞ std.formats.properties.Decode b"watches.limit: 8\n"
    settings ← defaults std.formats.properties.Merge deployment
    ⟨found: raw⟩ ↞ settings std.formats.properties.Lookup "watches.limit"
    ⟨number: limit⟩ ↞ ℤ std.math.number.Parse raw
    limit = 8
    (settings std.formats.properties.Lookup "spring.application.name") ≡ ⟨found: "desk"⟩
    (settings std.formats.properties.Lookup "missing") ≡ ⟨absent: ⟨⟩⟩
```

`Parse` returns `⟨properties: rows⟩`. Each row contains `key` and `value` text. The vector keeps every assignment in source order. This lets a strict application detect duplicates before applying them. `Lookup` returns the last definition, even when its value is empty. `Merge` concatenates the two layers and keeps the final occurrence of each key in the order of those final assignments. It does not modify either input.

[Spring Boot external configuration](https://docs.spring.io/spring-boot/reference/features/external-config.html) adds application behavior around this format. Profile selection, relaxed binding, environment lookup, placeholder substitution, type conversion and validation are separate from parsing. A value such as `${PORT:8080}` stays literal. Call `std.math.number.Parse` or your own validator after lookup.

## Choose a byte encoding

| Input | Read | Write |
| --- | --- | --- |
| Hapanta text | `Parse` | `Format` |
| UTF-8 bytes | `Decode` | `Encode` |
| ISO-8859-1 bytes, compatible with Java byte streams | `DecodeLatin1` | `EncodeLatin1` |

The UTF-8 reader reports `⟨invalid: ⟨byte: offset⟩⟩` at a zero-based byte offset. There is no implicit fallback to Latin-1. The Latin-1 writer emits ASCII with Unicode escapes for non-ASCII UTF-16 code units. A supplementary scalar takes two escapes. Both writers use one assignment per line, an equals sign and LF. They preserve key order and value contents. Reformatting discards comments and original spacing and adds no timestamp.

```hapanta
"Write a Windows path and a non-ASCII value for a Java byte stream" ⊨
    rows ← [⟨key: "host name", value: "München"⟩ ⋄ ⟨key: "root", value: "C:\\data"⟩]
    bytes ← std.formats.properties.EncodeLatin1 rows
    ∧/ bytes < 128u8
    (std.formats.properties.DecodeLatin1 bytes) ≡ ⟨properties: rows⟩
    (std.formats.properties.Decode std.formats.properties.Encode rows) ≡ ⟨properties: rows⟩
```

For file access, first read bytes through the application's file grant, then call the chosen decoder. The parser and writer themselves perform no I/O. Use the same functions on bytes packaged into an executable.

## How a logical line is read

1. CR, LF and CRLF separate physical lines. Leading spaces, tabs and form feeds are skipped. A leading unescaped `#` or `!` starts a comment. A marker after a value is literal.
2. An odd run of trailing backslashes joins the next line. The final backslash, newline and indentation of the next line disappear. A continued line can begin with a literal comment marker.
3. The first unescaped space, tab, form feed, `=` or `:` ends the key. After whitespace the parser also consumes one optional separator and following whitespace. A bare key has an empty value. A line beginning with `=` has an empty key.
4. Escapes are decoded after separating the key and value. `\t`, `\n`, `\r` and `\f` name control characters. Backslash quotes other characters literally. A Unicode escape uses exactly one `u` and four hexadecimal digits. A malformed escape or unpaired surrogate returns `⟨invalid: ⟨line, field⟩⟩` with the one-based starting line and either `"key"` or `"value"`.

```properties
# One key containing a space
host\ name = localhost
description = first part \
              and second part
path=C\:\\data
city=M\u00FCnchen
```

The description retains the space before the continuation. A trailing space in an ordinary value is data too.
